// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ORIENTATION_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ORIENTATION_HPP

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <type_traits>

#include <boost/geometry/core/coordinate_dimension.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_operands.hpp>
#include <boost/geometry/strategy/cartesian/side_robust.hpp>
#include <boost/geometry/util/select_most_precise.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

namespace orientation_detail
{

template <typename CoordinateType, typename Point>
constexpr bool native_input =
    geometry::dimension<Point>::value == 2
    && std::is_same<geometry::coordinate_system_t<Point>, cs::cartesian>::value
    && native_coordinate_supported<geometry::coordinate_type_t<Point>>::value
    && lossless_coordinate_conversion<geometry::coordinate_type_t<Point>, CoordinateType>;

// Subtract before conversion so that a large common translation does not
// manufacture uncertainty. Unsigned subtraction covers the full native span.
struct integer_delta
{
    std::uint64_t magnitude;
    bool negative;

    double approximate() const { return negative ? -double(magnitude) : double(magnitude); }
    auto expanded() const
    {
        auto result = expand_coordinate(magnitude);
        if (negative)
            for (std::size_t i = 0; i < result.size; ++i) result.components[i] = -result.components[i];
        return result;
    }
};

template <typename CoordinateType>
integer_delta difference(CoordinateType from, CoordinateType to)
{
    auto const a = static_cast<std::uint64_t>(from), b = static_cast<std::uint64_t>(to);
    return to < from ? integer_delta{a - b, true} : integer_delta{b - a, false};
}

template <typename CoordinateType, typename A, typename B, typename P>
inline int orientation(A const& a, B const& b, P const& c, std::true_type)
{
    auto const ax = CoordinateType(geometry::get<0>(a)), ay = CoordinateType(geometry::get<1>(a));
    auto const ux = difference(ax, CoordinateType(geometry::get<0>(b)));
    auto const uy = difference(ay, CoordinateType(geometry::get<1>(b)));
    auto const vx = difference(ax, CoordinateType(geometry::get<0>(c)));
    auto const vy = difference(ay, CoordinateType(geometry::get<1>(c)));
    if (geometry::detail::semi_static_error::filters_enabled)
    {
        double const left = ux.approximate() * vy.approximate();
        double const right = uy.approximate() * vx.approximate();
        double const det = left - right;
        // Each conversion errs by at most 2u relatively, followed by one
        // multiplication and one subtraction. Allow 16u in the rounded sum.
        constexpr double coefficient = 8 * std::numeric_limits<double>::epsilon();
        double const error = coefficient * (std::abs(left) + std::abs(right));
        if (std::abs(det) > error) return det > 0 ? 1 : -1;
        if (std::abs(det) + error < 1) return 0; // the exact determinant is integral
    }
    return (ux.expanded() * vy.expanded() - uy.expanded() * vx.expanded()).sign();
}

// orient2d also serves epsilon-based callers. Its exact sign has no use
// for the scale of those comparisons, including on the adaptive path.
struct no_epsilon_scale
{
    no_epsilon_scale() = default;
    no_epsilon_scale(double, double, double, double) {}
};

template <typename CoordinateType, typename A, typename B, typename P>
inline int orientation(A const& a, B const& b, P const& c, std::false_type)
{
    no_epsilon_scale unused;
    auto const det = strategy::side::side_robust<double, strategy::side::fp_equals_policy, 3>
        ::side_value<double>(a, b, c, unused);
    return (det > 0) - (det < 0);
}

} // namespace orientation_detail

// Public within exact_cartesian for native-input callers such as segment
// rejection. Implicit points retain their separate exact representation.
template <typename CoordinateType, typename A, typename B, typename P>
inline int native_orientation(A const& a, B const& b, P const& p)
{
    using namespace orientation_detail;
    static_assert(native_coordinate_supported<CoordinateType>::value && native_input<CoordinateType, A>
        && native_input<CoordinateType, B> && native_input<CoordinateType, P>,
        "Native orientation requires losslessly promotable 2D Cartesian inputs");
    return orientation<CoordinateType>(a, b, p, std::integral_constant<bool,
        (std::numeric_limits<CoordinateType>::digits > std::numeric_limits<double>::digits)>{});
}

namespace operation_predicate_detail
{

template <typename A, typename B, typename P>
constexpr bool on_support_available =
    native_operand<A>::value && native_operand<B>::value && record_point<P>::value;

template <typename OperationTypes, typename A, typename B, typename P,
          std::enable_if_t<!on_support_available<A, B, P>, int> = 0>
bool on_support(A const&, B const&, P const&) { return false; }

template <typename OperationTypes, typename A, typename B, typename P,
          std::enable_if_t<on_support_available<A, B, P>, int> = 0>
bool on_support(A const& a, B const& b, P const& point)
{
    auto const& record = point.record();
    if (!record.context) return false;
    using C = typename OperationTypes::coordinate_type;
    for (auto const& edge : record.supports)
    {
        auto const support = record.context->support_coordinates(edge);
        if (support[0] == support[2] && support[1] == support[3]) continue;
        model::point<C, 2, cs::cartesian> const first(support[0], support[1]);
        model::point<C, 2, cs::cartesian> const second(support[2], support[3]);
        if (native_orientation<C>(first, second, a) == 0
            && native_orientation<C>(first, second, b) == 0) return true;
    }
    return false;
}

template <typename OperationTypes, typename A, typename B, typename P>
int orientation(A const& a, B const& b, P const& p, std::true_type)
{
    return native_orientation<typename OperationTypes::coordinate_type>(a, b, p);
}

template <typename OperationTypes, typename A, typename B, typename P>
int orientation(A const& a, B const& b, P const& p, std::false_type)
{
    int result;
    if (orientation_filter<OperationTypes>(a, b, p, result,
            std::integral_constant<bool, bounded_operand<OperationTypes, A>
                && bounded_operand<OperationTypes, B> && bounded_operand<OperationTypes, P>>{}))
        return result;
    if (same_intersection(a, b) || same_intersection(a, p) || same_intersection(b, p)) return 0;
    if (on_support<OperationTypes>(a, b, p) || on_support<OperationTypes>(b, p, a) || on_support<OperationTypes>(p, a, b)) return 0;
    return expanded_orientation(expanded_point_of(a), expanded_point_of(b), expanded_point_of(p));
}

template <typename OperationTypes, typename A, typename B, typename P>
int orientation(A const& a, B const& b, P const& p)
{
    using native = std::integral_constant<bool,
        native_operand<A>::value && native_operand<B>::value && native_operand<P>::value>;
    return orientation<OperationTypes>(a, b, p, native{});
}

} // namespace operation_predicate_detail

template <typename OperationTypes, typename A, typename B, typename P>
int operation_orientation(A const& a, B const& b, P const& p)
{
    return operation_predicate_detail::visit(a, b, p, [](auto const& x, auto const& y, auto const& z)
    { return operation_predicate_detail::orientation<OperationTypes>(x, y, z); });
}

namespace orientation_detail
{
using operation_predicate_detail::approximation;

template <typename CoordinateType, typename Selected, typename A, typename B, typename P>
int orient_native(A const& a, B const& b, P const& p, std::true_type)
{
    return native_orientation<Selected>(a, b, p);
}

template <typename CoordinateType, typename Selected, typename A, typename B, typename P>
int orient_native(A const& a, B const& b, P const& p, std::false_type)
{
    static_assert(std::is_void<CoordinateType>::value,
                  "Exact strategy inputs must admit lossless coordinate promotion");
    auto const first = approximation(a);
    auto const second = approximation(b);
    auto const third = approximation(p);
    int sign;
    if (forward_error::try_orientation_sign(first, second, third, sign)) return sign;
    // Internal search bounds may have a different native format.
    if (forward_error::detail::exact_coordinates(first)
        && forward_error::detail::exact_coordinates(second)
        && forward_error::detail::exact_coordinates(third))
        return strategy::side::side_robust<double, strategy::side::fp_equals_policy, 3>
            ::apply(a, b, p);
    return expanded_orientation(expanded_point_of(a), expanded_point_of(b), expanded_point_of(p));
}

template <typename CoordinateType, typename A, typename B, typename P>
int orient_input(A const& a, B const& b, P const& p)
{
    static_assert(operation_predicate_detail::all_native<A, B, P>::value,
                  "Exact Cartesian orientation requires native coordinates");
    using selected = std::conditional_t<std::is_void<CoordinateType>::value,
        typename geometry::select_most_precise<geometry::coordinate_type_t<A>,
            geometry::coordinate_type_t<B>, geometry::coordinate_type_t<P>>::type, CoordinateType>;
    using lossless = std::integral_constant<bool,
        lossless_coordinate_conversion<geometry::coordinate_type_t<A>, selected>
        && lossless_coordinate_conversion<geometry::coordinate_type_t<B>, selected>
        && lossless_coordinate_conversion<geometry::coordinate_type_t<P>, selected>>;
    return orient_native<CoordinateType, selected>(a, b, p, lossless{});
}

template <typename CoordinateType, typename Types, typename A, typename B, typename P>
int orient(A const& a, B const& b, P const& p, std::true_type)
{
    return orient_input<CoordinateType>(a, b, p);
}

template <typename CoordinateType, typename Types, typename A, typename B, typename P>
int orient(A const& a, B const& b, P const& p, std::false_type)
{
    return operation_orientation<Types>(a, b, p);
}

} // namespace orientation_detail

template <typename CoordinateType = void, typename A, typename B, typename P>
inline int static_orientation(A const& a, B const& b, P const& p)
{
    using types = operation_predicate_detail::select_operation_types<void, A, B, P>;
    return orientation_detail::orient<CoordinateType, types>(a, b, p, std::is_void<types>{});
}

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
