// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_PREDICATE_OPERANDS_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_PREDICATE_OPERANDS_HPP

#include <array>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>

#include <boost/geometry/strategies/cartesian/exact/operation_geometry.hpp>
#include <boost/geometry/strategies/cartesian/exact/forward_error.hpp>
#include <boost/geometry/strategies/cartesian/exact/ulp_filter.hpp>

#include <boost/geometry/views/detail/iterator_point_view.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

template <typename OperationTypes> class midpoint_query;

namespace operation_predicate_detail
{
template <typename... Points> struct common_operation_types;
template <> struct common_operation_types<> { using type = void; };
template <typename Point, typename... Points>
struct common_operation_types<Point, Points...>
{
    using first = typename operation_types_of<Point>::type;
    using rest = typename common_operation_types<Points...>::type;
    static_assert(std::is_void<first>::value || std::is_void<rest>::value
        || std::is_same<first, rest>::value, "Exact predicate operands must have matching operation types");
    using type = std::conditional_t<std::is_void<first>::value, rest, first>;
};

template <typename Explicit, typename... Points>
using select_operation_types = std::conditional_t<std::is_void<Explicit>::value,
    typename common_operation_types<Points...>::type, Explicit>;

template <typename Point>
using native_point = native_coordinate_supported<geometry::coordinate_type_t<Point>>;

template <typename A, typename B, typename P>
using all_native = std::integral_constant<bool,
    native_point<A>::value && native_point<B>::value && native_point<P>::value>;

template <typename T> using has_operation_types = std::integral_constant<bool, !std::is_void<typename operation_types_of<T>::type>::value>;

template <typename A, typename B>
bool same_intersection(A const&, B const&) { return false; }

template <typename OperationTypes>
bool same_intersection(point_ref<OperationTypes> const& a, point_ref<OperationTypes> const& b)
{
    auto const& x = a.record();
    auto const& y = b.record();
    if (&x == &y) return true;
    if (x.context != y.context) return false;
    // A unique crossing of the same original supports is the same exact point,
    // even when separate turn records own it. Never compare rounded coordinates.
    return x.supports == y.supports
        || (x.supports[0] == y.supports[1] && x.supports[1] == y.supports[0]);
}

template <typename P, bool Indirect = has_operation_types<P>::value>
struct native_operand : native_coordinate_supported<geometry::coordinate_type_t<P>> {};
template <typename P> struct native_operand<P, true> : std::false_type {};

template <typename P, bool Native = native_operand<P>::value>
struct exact_double : std::false_type {};
template <typename P> struct exact_double<P, true>
    : std::integral_constant<bool, std::numeric_limits<geometry::coordinate_type_t<P>>::digits
                                   <= std::numeric_limits<double>::digits> {};

template <typename P, typename F>
decltype(auto) visit(P const& point, F&& function)
{
    return function(point);
}

template <typename OriginalTypes, typename F>
decltype(auto) visit(point_ref<OriginalTypes> const& point, F&& function)
{
    return point.visit(std::forward<F>(function));
}

template <typename A, typename F>
decltype(auto) visit_iterator(geometry::detail::iterator_point_view<A> const& point,
                              F&& function, std::true_type)
{
    return visit(point.read(), std::forward<F>(function));
}

template <typename A, typename F>
decltype(auto) visit_iterator(geometry::detail::iterator_point_view<A> const& point,
                              F&& function, std::false_type)
{
    return function(point);
}

template <typename A, typename F>
decltype(auto) visit(geometry::detail::iterator_point_view<A> const& point, F&& function)
{
    using input = typename geometry::detail::iterator_point_view<A>::point_type;
    return visit_iterator(point, std::forward<F>(function), has_operation_types<input>{});
}

template <typename A, typename B, typename F>
decltype(auto) visit(A const& a, B const& b, F&& function)
{
    return visit(a, [&](auto const& x) -> decltype(auto)
    { return visit(b, [&](auto const& y) -> decltype(auto) { return function(x, y); }); });
}

template <typename A, typename B, typename P, typename F>
decltype(auto) visit(A const& a, B const& b, P const& p, F&& function)
{
    return visit(a, b, [&](auto const& x, auto const& y) -> decltype(auto)
    { return visit(p, [&](auto const& z) -> decltype(auto) { return function(x, y, z); }); });
}


// The visitor selects a construction for point_ref operands. A midpoint
// is either exactly representable or rounded from its exact quotient.
template <typename Types, typename P>
constexpr bool bounded_operand =
    exact_double<P>::value || std::is_same<P, point_ref<Types>>::value
                           || std::is_same<P, midpoint_query<Types>>::value;

template <std::size_t D, typename P, std::enable_if_t<native_operand<P>::value, int> = 0>
double bounded_ordinate(P const& point) { return double(geometry::get<D>(point)); }

template <std::size_t D, typename Types>
double bounded_ordinate(point_ref<Types> const& point) { return point.record().approximate[D]; }

template <std::size_t D, typename Types>
double bounded_ordinate(midpoint_query<Types> const& point) { return point.approximate(D); }

template <typename P>
ulp_filter::coordinates bounded_coordinates(P const& p)
{
    return {{bounded_ordinate<0>(p), bounded_ordinate<1>(p)}};
}

template <typename Types>
ulp_filter::coordinates bounded_coordinates(point_ref<Types> const& p)
{
    return p.record().approximate;
}

template <typename I>
ulp_filter::coordinates bounded_coordinates(geometry::detail::iterator_point_view<I> const& view)
{
    auto&& p = view.read();
    using C = geometry::coordinate_type_t<geometry::detail::iterator_point_view<I>>;
    // Access through the advertised coordinate format, even for a wider proxy.
    C const x = geometry::get<0>(p), y = geometry::get<1>(p);
    return {{double(x), double(y)}};
}

template <std::size_t D, typename P,
          std::enable_if_t<!has_operation_types<P>::value, int> = 0>
scalar_approximation coordinate_approximation(P const& point)
{
    return forward_error::native_approximation(geometry::get<D>(point));
}

template <std::size_t D, typename P,
          std::enable_if_t<has_operation_types<P>::value, int> = 0>
scalar_approximation coordinate_approximation(P const& point)
{
    return point.approximation(D);
}

template <typename P>
forward_error::point_approximation approximation(P const& point)
{
    return {{coordinate_approximation<0>(point), coordinate_approximation<1>(point)}};
}

template <typename Types, typename A, typename B, typename P>
bool orientation_filter(A const& a, B const& b, P const& p, int& result, std::true_type)
{
    using a_exact = exact_double<A>;
    using b_exact = exact_double<B>;
    using p_exact = exact_double<P>;
    return ulp_filter::try_orientation_sign<!a_exact::value, !b_exact::value, !p_exact::value>(
        bounded_coordinates(a), bounded_coordinates(b), bounded_coordinates(p), result);
}

template <typename Types, typename A, typename B, typename P>
bool orientation_filter(A const& a, B const& b, P const& p, int& result, std::false_type)
{
    return forward_error::try_orientation_sign(approximation(a), approximation(b), approximation(p), result);
}

} // namespace operation_predicate_detail

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
