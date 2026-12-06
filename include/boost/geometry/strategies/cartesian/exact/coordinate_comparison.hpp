// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_COORDINATE_COMPARISON_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_COORDINATE_COMPARISON_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>
#include <stdexcept>
#include <type_traits>

#include <boost/geometry/strategies/cartesian/exact/predicate_operands.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

namespace operation_predicate_detail
{

template <bool AI, bool BI>
inline bool try_compare_rounded(double a, double b, int& result)
{
    if (!geometry::detail::semi_static_error::filters_enabled) return false;
    // Monotone rounding certifies every strict comparison.
    result = int(a > b) - int(a < b);
    return result != 0 || !(AI || BI);
}

template <std::size_t D, typename OperationTypes, typename OriginalTypes>
bool native_coordinate(point_ref<OriginalTypes> const& point,
                       typename OperationTypes::coordinate_type& output)
{
    return point.native_coordinate(D, output);
}

template <std::size_t D, typename OperationTypes, typename P, std::enable_if_t<native_operand<P>::value, int> = 0>
bool native_coordinate(P const& point, typename OperationTypes::coordinate_type& output)
{
    if (!lossless_coordinate_conversion<geometry::coordinate_type_t<P>, typename OperationTypes::coordinate_type>)
        return false;
    output = geometry::get<D>(point);
    return true;
}

template <std::size_t D, typename OperationTypes, typename P,
          std::enable_if_t<!native_operand<P>::value && !record_point<P>::value, int> = 0>
bool native_coordinate(P const&, typename OperationTypes::coordinate_type&) { return false; }

template <std::size_t D, typename OperationTypes, typename A, typename B>
bool coordinate_filter(A const& a, B const& b, int& result, std::true_type)
{
    return try_compare_rounded<!exact_double<A>::value, !exact_double<B>::value>(
        bounded_ordinate<D>(a), bounded_ordinate<D>(b), result);
}

template <std::size_t D, typename OperationTypes, typename A, typename B>
bool coordinate_filter(A const& a, B const& b, int& result, std::false_type)
{
    auto const x = coordinate_approximation<D>(a), y = coordinate_approximation<D>(b);
    return forward_error::try_compare_scalars(x, y, result);
}

template <std::size_t D, typename OperationTypes, typename A, typename B>
bool coordinate_filter(A const& a, B const& b, int& result)
{
    return coordinate_filter<D, OperationTypes>(a, b, result, std::integral_constant<bool,
        bounded_operand<OperationTypes, A> && bounded_operand<OperationTypes, B>>{});
}

template <typename A, typename B>
bool same_record(A const&, B const&) { return false; }

template <typename Types>
bool same_record(point_ref<Types> const& a, point_ref<Types> const& b)
{
    return &a.record() == &b.record();
}

template <typename C, typename A, typename B,
          bool Native = native_operand<A>::value && native_operand<B>::value>
struct direct_coordinate_comparison : std::false_type {};

template <typename C, typename A, typename B>
struct direct_coordinate_comparison<C, A, B, true>
    : std::integral_constant<bool,
        lossless_coordinate_conversion<geometry::coordinate_type_t<A>, C>
        && lossless_coordinate_conversion<geometry::coordinate_type_t<B>, C>> {};

template <std::size_t D, typename OperationTypes, typename A, typename B>
int compare_coordinate(A const& a, B const& b, std::true_type)
{
    using C = typename OperationTypes::coordinate_type;
    C const x = geometry::get<D>(a), y = geometry::get<D>(b);
    return int(x > y) - int(x < y);
}

template <std::size_t D, typename OperationTypes, typename A, typename B>
int compare_coordinate(A const& a, B const& b, std::false_type)
{
    int result;
    if (coordinate_filter<D, OperationTypes>(a, b, result)) return result;
    if (same_intersection(a, b)) return 0;
    typename OperationTypes::coordinate_type x, y;
    if (native_coordinate<D, OperationTypes>(a, x) && native_coordinate<D, OperationTypes>(b, y))
        return int(x > y) - int(x < y);
    return compare_expanded_coordinate(expanded_point_of(a), expanded_point_of(b), D);
}

template <std::size_t D, typename OperationTypes, typename A, typename B>
int compare_coordinate(A const& a, B const& b)
{
    static_assert(D < 2, "Exact Cartesian coordinate dimension");
    if (same_record(a, b)) return 0;
    // Search bounds may use a different native type than the input coordinates.
    using C = typename OperationTypes::coordinate_type;
    return compare_coordinate<D, OperationTypes>(a, b, direct_coordinate_comparison<C, A, B>{});
}

template <typename OperationTypes, typename A, typename B>
bool equal(A const& a, B const& b, std::true_type)
{
    return compare_coordinate<0, OperationTypes>(a, b) == 0 && compare_coordinate<1, OperationTypes>(a, b) == 0;
}

template <typename OperationTypes, typename A, typename B>
bool equal(A const& a, B const& b, std::false_type)
{
    int x, y;
    bool const cx = coordinate_filter<0, OperationTypes>(a, b, x);
    if (cx && x != 0) return false;
    bool const cy = coordinate_filter<1, OperationTypes>(a, b, y);
    if (cy && y != 0) return false;
    if (cx && cy) return true;
    if (same_intersection(a, b)) return true;
    auto const first = expanded_point_of(a);
    auto const second = expanded_point_of(b);
    return (cx || compare_expanded_coordinate(first, second, 0) == 0)
        && (cy || compare_expanded_coordinate(first, second, 1) == 0);
}

template <typename OperationTypes, typename A, typename B>
bool equal(A const& a, B const& b)
{
    if (std::is_same<A, B>::value && static_cast<void const*>(&a) == static_cast<void const*>(&b))
        return true;
    if (same_record(a, b)) return true;
    using native = std::integral_constant<bool, native_operand<A>::value && native_operand<B>::value>;
    return equal<OperationTypes>(a, b, native{});
}

} // namespace operation_predicate_detail

template <std::size_t D, typename OperationTypes, typename A, typename B>
int operation_compare_coordinate(A const& a, B const& b)
{
    return operation_predicate_detail::visit(a, b, [](auto const& x, auto const& y)
    { return operation_predicate_detail::compare_coordinate<D, OperationTypes>(x, y); });
}

template <typename OperationTypes, typename A, typename B>
bool operation_equal(A const& a, B const& b)
{
    return operation_predicate_detail::visit(a, b, [](auto const& x, auto const& y)
    { return operation_predicate_detail::equal<OperationTypes>(x, y); });
}

namespace coordinate_comparison_detail
{
using operation_predicate_detail::native_point;

struct coordinate_predicate
{
    template <typename T, typename U>
    static int compare(T const& x, U const& y, std::integral_constant<int, 0>)
    {
        return (x > y) - (x < y);
    }

    template <typename T, typename U>
    static int compare(T const& x, U const& y, std::integral_constant<int, 1>)
    {
        int result;
        if (forward_error::try_compare_scalars(forward_error::native_approximation(x),
                                               forward_error::native_approximation(y), result)) return result;
        return (expand_coordinate(x) - expand_coordinate(y)).sign();
    }
};

template <std::size_t D, typename Types, typename A, typename B>
int compare(A const& a, B const& b, std::true_type)
{
    using first = geometry::coordinate_type_t<A>;
    using second = geometry::coordinate_type_t<B>;
    static_assert(native_point<A>::value && native_point<B>::value,
                  "Exact Cartesian comparison requires native coordinates");
    using mode = std::integral_constant<int, std::is_same<first, second>::value ? 0 : 1>;
    return coordinate_predicate::compare(geometry::get<D>(a), geometry::get<D>(b), mode{});
}

template <std::size_t D, typename Types, typename A, typename B>
int compare(A const& a, B const& b, std::false_type)
{
    return operation_compare_coordinate<D, Types>(a, b);
}

template <std::size_t D, typename Types, typename A, typename B>
int compare(A const& a, B const& b)
{
    return compare<D, Types>(a, b, std::is_void<Types>{});
}

template <typename Types, typename A, typename B>
bool equal(A const& a, B const& b, std::true_type)
{
    return compare<0, Types>(a, b) == 0 && compare<1, Types>(a, b) == 0;
}

template <typename Types, typename A, typename B>
bool equal(A const& a, B const& b, std::false_type)
{
    return operation_equal<Types>(a, b);
}

} // namespace coordinate_comparison_detail

template <std::size_t D, typename CoordinateType = void, typename A, typename B>
inline int static_compare_coordinate(A const& a, B const& b)
{
    using types = operation_predicate_detail::select_operation_types<void, A, B>;
    return coordinate_comparison_detail::compare<D, types>(a, b);
}

template <typename CoordinateType = void, typename A, typename B>
inline int static_compare_points(A const& a, B const& b)
{
    using types = operation_predicate_detail::select_operation_types<void, A, B>;
    int const x = coordinate_comparison_detail::compare<0, types>(a, b);
    return x != 0 ? x : coordinate_comparison_detail::compare<1, types>(a, b);
}

template <typename CoordinateType = void, typename A, typename B>
inline bool static_equal_points(A const& a, B const& b)
{
    using types = operation_predicate_detail::select_operation_types<void, A, B>;
    return coordinate_comparison_detail::equal<types>(a, b, std::is_void<types>{});
}

// Projection ordering is not an incidence test. The caller retains its
// topological checks; reversing A->B reverses the selected coordinate order.
// Ratio-free ordering supplies the operation types and treats a zero-length segment as a tie.
template <typename CoordinateType = void, typename OperationTypes = void,
          typename A, typename B, typename P, typename Q>
inline int compare_along_segment(A const& a, B const& b, P const& p, Q const& q)
{
    auto const compare = [](auto axis, auto const& first, auto const& second)
    {
        constexpr std::size_t dim = decltype(axis)::value;
        using types = operation_predicate_detail::select_operation_types<
            OperationTypes, decltype(first), decltype(second)>;
        return coordinate_comparison_detail::compare<dim, types>(first, second);
    };
    std::integral_constant<std::size_t, 0> const x;
    std::integral_constant<std::size_t, 1> const y;
    int const dx = compare(x, b, a);
    if (dx != 0) return dx * compare(x, p, q);
    int const dy = compare(y, b, a);
    return dy == 0 ? 0 : dy * compare(y, p, q);
}

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
