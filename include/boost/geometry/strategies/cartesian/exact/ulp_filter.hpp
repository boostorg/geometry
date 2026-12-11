// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ULP_FILTER_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ULP_FILTER_HPP

#include <array>
#include <cstddef>

#include <boost/geometry/strategies/cartesian/exact/forward_error.hpp>
#include <boost/geometry/util/detail/semi_static_error.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian { namespace ulp_filter
{

// Binary64, nearest/ties-even, no overflow or reassociation.
// A declined sign requests the exact predicate.

using coordinates = std::array<double, 2>;

namespace detail
{
namespace bound_rules = geometry::detail::semi_static_error;

template <bool Implicit>
struct certified_point { coordinates value; };

struct bilinear_ops
{
    template <bool AI, bool BI>
    static auto difference(certified_point<AI> const& a, certified_point<BI> const& b)
    {
        return linear_formula::difference(a.value, b.value, [](double x, double y)
        {
            return bound_rules::difference<BI ? 1 : 0, AI ? 1 : 0>(x, y);
        });
    }

    template <typename A, typename B>
    static scalar_approximation cross(A const& a, B const& b)
    {
        auto const left = bound_rules::product(a[0], b[1]);
        auto const right = bound_rules::product(a[1], b[0]);
        return {left.head - right.head, bound_rules::bilinear_bound(left, right)};
    }
};

} // namespace detail

template <bool AI, bool BI, bool PI>
inline bool try_orientation_sign(coordinates const& a, coordinates const& b,
                              coordinates const& p, int& result)
{
    if (!geometry::detail::semi_static_error::filters_enabled) return false;
    scalar_approximation const d = linear_formula::orientation(detail::bilinear_ops{},
        detail::certified_point<AI>{a}, detail::certified_point<BI>{b}, detail::certified_point<PI>{p});
    return d.try_sign<false>(result);
}

}}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian::ulp_filter

#endif
