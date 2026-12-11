// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_MIDPOINT_QUERY_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_MIDPOINT_QUERY_HPP

#include <array>
#include <cfenv>
#include <cmath>
#include <cstddef>
#include <limits>
#include <type_traits>
#include <utility>
#include <boost/assert.hpp>

#include <boost/geometry/strategies/cartesian/exact/operation_geometry.hpp>
#include <boost/geometry/strategies/cartesian/exact/forward_error.hpp>
#include <boost/geometry/util/detail/semi_static_error.hpp>
#include <boost/geometry/util/detail/expansion.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

// A query is not a geometry vertex or an original-edge support. Its factories
// accept only geometry points; no query can become a recursive construction leaf.
template <typename OperationTypes>
class midpoint_query
{
    template <typename Point, typename Tag = geometry::tag_t<std::decay_t<Point>>>
    struct geometry_operand : std::false_type {};
    template <typename Point>
    struct geometry_operand<Point, point_tag> : std::integral_constant<bool,
        std::is_same<std::decay_t<Point>, point_ref<OperationTypes>>::value
        || (native_coordinate_supported<geometry::coordinate_type_t<std::decay_t<Point>>>::value
            && lossless_coordinate_conversion<geometry::coordinate_type_t<std::decay_t<Point>>,
                typename OperationTypes::coordinate_type>)>
    {};

    template <typename Point>
    static bool try_native_coordinate(Point const& point, std::size_t axis, double& output)
    {
        auto const estimate = forward_error::native_approximation(
            axis == 0 ? geometry::get<0>(point) : geometry::get<1>(point));
        output = estimate.value;
        return estimate.error == 0;
    }

    static bool try_native_coordinate(point_ref<OperationTypes> const& point, std::size_t axis, double& output)
    {
        typename OperationTypes::coordinate_type value;
        if (!point.native_coordinate(axis, value)) return false;
        auto const estimate = forward_error::native_approximation(value);
        output = estimate.value;
        return estimate.error == 0;
    }

    static bool try_midpoint(double a, double b, double& output)
    {
        double const limit = (std::numeric_limits<double>::max)() / 2;
        if (std::abs(a) <= limit && std::abs(b) <= limit)
        {
            auto const parts = geometry::detail::precise_math::two_sum(a, b);
            double const sum = parts[0];
            if (parts[1] != 0) return false;
            double const half = sum * 0.5;
            // Doubling is exact here; this also rejects lost subnormal half-bits.
            if ((half + half) != sum) return false;
            output = half;
            return true;
        }
        // Avoid an overflowing sum: scale each operand only when that scaling is
        // exact, then require an error-free scaled sum.
        double const half_a = a * 0.5, half_b = b * 0.5;
        if ((half_a + half_a) != a || (half_b + half_b) != b) return false;
        auto const parts = geometry::detail::precise_math::two_sum(half_a, half_b);
        if (parts[1] != 0) return false;
        output = parts[0];
        return true;
    }

public:
    using operation_types = OperationTypes;
    using coordinate_type = typename OperationTypes::coordinate_type;
    using endpoint = expanded_intersection_for<coordinate_type>;
    using expanded_type = decltype(expand_midpoint(std::declval<endpoint const&>(),
                                                   std::declval<endpoint const&>()));

    template <typename A, typename B, typename Apply>
    static decltype(auto) apply(A const& a, B const& b, Apply const& use)
    {
        static_assert(geometry_operand<A>::value && geometry_operand<B>::value
            && geometry::dimension<A>::value == 2 && geometry::dimension<B>::value == 2
            && std::is_same<geometry::coordinate_system_t<A>, cs::cartesian>::value
            && std::is_same<geometry::coordinate_system_t<B>, cs::cartesian>::value,
            "Exact Cartesian queries require two-dimensional Cartesian points");
#ifndef NDEBUG
        BOOST_ASSERT(std::fegetround() == FE_TONEAREST);
#endif
        std::array<double, 2> first, second, result;
        if (geometry::detail::semi_static_error::filters_enabled
            && try_native_coordinate(a, 0, first[0])
            && try_native_coordinate(a, 1, first[1])
            && try_native_coordinate(b, 0, second[0])
            && try_native_coordinate(b, 1, second[1])
            && try_midpoint(first[0], second[0], result[0])
            && try_midpoint(first[1], second[1], result[1]))
            return use(midpoint_query{nullptr, result});
        return apply_exact(a, b, use);
    }

    expanded_type expanded() const
    {
        if (m_exact) return *m_exact;
        expanded_type result;
        copy_expanded_point(result, expand_coordinates(m_approximate[0], m_approximate[1]));
        return result;
    }

private:
    template <typename A, typename B, typename Apply>
    static decltype(auto) apply_exact(A const& a, B const& b, Apply const& use)
    {
        auto const value = expand_midpoint(expanded_point_of(a), expanded_point_of(b));
        expanded_type exact;
        copy_expanded_point(exact, value);
        std::array<double, 2> approximate;
        for (std::size_t d = 0; d != 2; ++d)
        {
            if (!construction_rounding::detail::try_round_quotient(
                    d == 0 ? exact.x : exact.y, exact.w, approximate[d]))
                throw std::domain_error("Midpoint has no finite Cartesian approximation");
        }
        return use(midpoint_query{&exact, approximate});
    }

public:
    double approximate(std::size_t dimension) const
    {
        BOOST_ASSERT(dimension < 2);
        return m_approximate[dimension];
    }
    scalar_approximation approximation(std::size_t dimension) const
    {
        double const value = approximate(dimension);
        return {value, m_exact ? construction_rounding::enclose(value).error : 0};
    }

private:
    midpoint_query(expanded_type const* exact, std::array<double, 2> approximate)
        : m_exact(exact), m_approximate(approximate) {}

    expanded_type const* m_exact;
    std::array<double, 2> m_approximate;
};

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
