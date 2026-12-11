// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_SEGMENT_EVENTS_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_SEGMENT_EVENTS_HPP

#include <array>
#include <type_traits>
#include <utility>
#include <boost/geometry/geometries/segment.hpp>
#include <boost/geometry/policies/relate/intersection_policy.hpp>
#include <boost/geometry/strategies/intersection_result.hpp>
#include <boost/geometry/strategies/side.hpp>
#include <boost/geometry/strategies/side_info.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace cartesian_segment_events
{

template <typename Policy, typename Position>
struct endpoint_policy : Policy {};

template <typename ReturnType, typename Position>
struct endpoint_policy<policies::relate::segments_intersection_points<ReturnType>, Position>
    : policies::relate::segments_intersection_points<ReturnType>
{
    using return_type = ReturnType;

    template <typename SegmentIntersectionInfo, typename Segment1, typename Segment2>
    static return_type segments_crosses(side_info const&, SegmentIntersectionInfo const& sinfo,
                                        Segment1 const& a, Segment2 const& b)
    {
        return_type result;
        result.count = 1;
        sinfo.calculate(result.intersections[0], a, b);
        return result;
    }

    template <typename SegmentIntersectionInfo, typename Point>
    static return_type segments_share_common_point(side_info const&, SegmentIntersectionInfo const&,
                                                   Point const& point)
    {
        return_type result;
        result.count = 1;
        result.intersections[0] = point;
        return result;
    }

    template <typename Segment1, typename Segment2, typename SegmentRatio>
    static return_type segments_collinear(Segment1 const& a, Segment2 const& b, bool,
        int a1_wrt_b, int a2_wrt_b, int b1_wrt_a, int b2_wrt_a,
        SegmentRatio const&, SegmentRatio const&, SegmentRatio const&, SegmentRatio const&)
    {
        return_type result;
        std::array<unsigned, 2> selected;
        auto append = [&](unsigned endpoint) { selected[result.count++] = endpoint; };
        if (a1_wrt_b >= segment_start && a1_wrt_b <= segment_end && result.count < 2) append(0);
        if (b1_wrt_a == segment_interior && result.count < 2) append(2);
        if (a2_wrt_b >= segment_start && a2_wrt_b <= segment_end && result.count < 2) append(1);
        if (b2_wrt_a == segment_interior && result.count < 2) append(3);
        auto visit = [&](unsigned endpoint, auto&& apply)
        {
            switch (endpoint)
            {
            case 0: return apply(a.first);
            case 1: return apply(a.second);
            case 2: return apply(b.first);
            default: return apply(b.second);
            }
        };
        // Order the exact endpoints before any rounding to the output type.
        if (result.count == 2 && visit(selected[1], [&](auto const& second)
            { return visit(selected[0], [&](auto const& first)
                { return Position::apply(a.first, a.second, second, first); }); }) < 0)
            std::swap(selected[0], selected[1]);
        for (std::size_t i = 0; i < result.count; ++i)
            visit(selected[i], [&](auto const& point)
                { result.intersections[i] = point; });
        return result;
    }

    template <typename Segment>
    static return_type degenerate(Segment const& segment, bool)
    {
        return_type result;
        result.count = 1;
        result.intersections[0] = segment.first;
        return result;
    }

    template <typename Segment, typename SegmentRatio>
    static return_type one_degenerate(Segment const& segment, SegmentRatio const&, bool a_degenerate)
    { return degenerate(segment, a_degenerate); }
};

template <typename ReturnType, typename Position>
struct endpoint_policy<policies::relate::segments_intersection_policy<ReturnType>, Position>
    : policies::relate::segments_points_and_direction<
        endpoint_policy<policies::relate::segments_intersection_points<ReturnType>, Position>>
{};

// The position strategy supplies ordinal locations, not segment fractions.
template <typename Policy, typename Position, typename SegmentRatio,
          typename A, typename B, typename Equal>
typename Policy::return_type collinear(A const& a, B const& b, Equal const& equal)
{
    auto const& a0 = a.first;
    auto const& a1 = a.second;
    auto const& b0 = b.first;
    auto const& b1 = b.second;
    bool const a_point = equal(a0, a1), b_point = equal(b0, b1);
    SegmentRatio const unused_ratio;
    if (a_point && b_point) return equal(a0, b0) ? Policy::degenerate(a, true) : Policy::disjoint();
    if (a_point || b_point)
    {
        int const location = a_point ? classify_collinear_position<Position>(b0, b1, a0)
                                     : classify_collinear_position<Position>(a0, a1, b0);
        if (location < segment_start || location > segment_end) return Policy::disjoint();
        return a_point ? Policy::one_degenerate(a, unused_ratio, true)
                       : Policy::one_degenerate(b, unused_ratio, false);
    }
    int const a1_wrt_b = classify_collinear_position<Position>(b0, b1, a0);
    int const a2_wrt_b = classify_collinear_position<Position>(b0, b1, a1);
    if ((a1_wrt_b == segment_before && a2_wrt_b == segment_before)
        || (a1_wrt_b == segment_after && a2_wrt_b == segment_after)) return Policy::disjoint();
    int const b1_wrt_a = classify_collinear_position<Position>(a0, a1, b0);
    int const b2_wrt_a = classify_collinear_position<Position>(a0, a1, b1);
    return Policy::segments_collinear(a, b, Position::apply(a0, a1, b0, b1) > 0,
        a1_wrt_b, a2_wrt_b, b1_wrt_a, b2_wrt_a, unused_ratio, unused_ratio, unused_ratio, unused_ratio);
}

template <typename Policy, typename P, typename Q,
          typename Side, typename Equal, typename RelateCollinear,
          typename MakeIntersectionInfo, typename GetEndpoint>
typename Policy::return_type classify(P const& p0, P const& p1, Q const& q0, Q const& q1,
    Side const& side, Equal const& equal, RelateCollinear const& relate_collinear,
    MakeIntersectionInfo const& make_intersection_info, GetEndpoint const& get_endpoint)
{
    model::referring_segment<P const> const a(p0, p1);
    model::referring_segment<Q const> const b(q0, q1);
    side_info sides;
    if (geometry::detail::disjoint_by_side(p0, p1, q0, q1, side, sides))
        return Policy::disjoint();
    if (sides.collinear()) return relate_collinear(a, b);

    int const sa0 = sides.get<0, 0>(), sa1 = sides.get<0, 1>();
    int const sb0 = sides.get<1, 0>(), sb1 = sides.get<1, 1>();
    int const endpoint_index = sa0 == 0 ? 0 : sa1 == 0 ? 1 : sb0 == 0 ? 2 : sb1 == 0 ? 3 : -1;
    auto const sinfo = make_intersection_info(endpoint_index);
    if (sa0 == 0 && (equal(p0, q0) || equal(p0, q1)))
        return Policy::segments_share_common_point(sides, sinfo, get_endpoint(p0, 0));
    if (sa1 == 0 && (equal(p1, q0) || equal(p1, q1)))
        return Policy::segments_share_common_point(sides, sinfo, get_endpoint(p1, 1));
    return Policy::segments_crosses(sides, sinfo, a, b);
}

}}}}} // namespace boost::geometry::strategies::detail::cartesian_segment_events

#endif
