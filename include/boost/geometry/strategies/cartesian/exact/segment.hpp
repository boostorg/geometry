// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Licensed under the Boost Software License, Version 1.0.
// http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_SEGMENT_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_SEGMENT_HPP

#include <boost/geometry/strategies/cartesian/detail/segment_events.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_dispatch.hpp>
#include <boost/geometry/strategies/intersection_result.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

struct segment_position_tag {};

struct ratio_free_segment_order
{
    template <typename A, typename B, typename P, typename Q>
    static int compare(A const& a, B const& b, P const& p, Q const& q)
    {
        return compare_along_segment<void, typename P::operation_types>(a, b, p, q);
    }
    template <typename P, typename Q>
    static bool equal(P const& p, Q const& q) { return operation_equal<typename P::operation_types>(p, q); }
};

template <typename CoordinateType>
struct segment_position
{
    template <typename A, typename B, typename P, typename Q>
    static int apply(A const& a, B const& b, P const& p, Q const& q)
    {
        return compare_along_segment<CoordinateType>(a, b, p, q);
    }
};

template <typename Policy, typename CoordinateType>
using segment_endpoint_policy = cartesian_segment_events::endpoint_policy
    <Policy, segment_position<CoordinateType>>;

template <typename Policy, typename CoordinateType, typename A, typename B>
typename Policy::return_type collinear_segment_event(A const& a, B const& b)
{
    return cartesian_segment_events::collinear<Policy, segment_position<CoordinateType>, segment_position_tag>(
        a, b, [](auto const& x, auto const& y) { return static_equal_points<CoordinateType>(x, y); });
}

} // namespace exact_cartesian

template <>
struct stores_fraction<exact_cartesian::ratio_free_segment_order> : std::false_type {};

}}}} // namespace boost::geometry::strategies::detail
#endif
