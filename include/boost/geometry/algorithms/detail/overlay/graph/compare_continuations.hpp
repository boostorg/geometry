// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GRAPH_COMPARE_CONTINUATIONS_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GRAPH_COMPARE_CONTINUATIONS_HPP

#include <boost/geometry/algorithms/detail/overlay/copy_segment_point.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_properties_ahead.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_ring.hpp>
#include <boost/geometry/algorithms/detail/overlay/graph/is_operation_included.hpp>
#include <boost/geometry/algorithms/detail/overlay/traversal_info.hpp>
#include <boost/geometry/algorithms/detail/overlay/turn_operation_id.hpp>

namespace boost { namespace geometry { namespace detail { namespace overlay
{

template <bool Reverse1, bool Reverse2, typename Geometry1, typename Geometry2,
          typename Turns, typename Strategy>
struct continuation_cursor
{
    using point_type = typename Turns::value_type::point_type;
    Geometry1 const& geometry1;
    Geometry2 const& geometry2;
    segment_identifier segment;
    point_type const& target;
    signed_size_type vertex_count, offset = 0;
    point_type point;

    continuation_cursor(Geometry1 const& g1, Geometry2 const& g2, Turns const& turns,
                        turn_operation_id const& toi)
        : geometry1(g1), geometry2(g2)
        , segment(turns[toi.turn_index].operations[toi.operation_index].seg_id)
        , target(turns[turns[toi.turn_index].operations[toi.operation_index].enriched.travels_to_ip_index].point)
    {
        auto const& turn = turns[toi.turn_index];
        auto const& enriched = turn.operations[toi.operation_index].enriched;
        auto last = segment;
        last.segment_index = enriched.travels_to_vertex_index;
        if (last.segment_index < 0)
        {
            vertex_count = 0;
            advance();
            return;
        }
        vertex_count = segment.source_index == 0 ? segment_distance(g1, segment, last)
                                                 : segment_distance(g2, segment, last);
        if (enriched.wraps_same_segment)
            vertex_count = segment.source_index == 0 ? segment_count_on_ring(g1, segment)
                                                     : segment_count_on_ring(g2, segment);
        advance();
    }

    bool at_turn() const { return offset > vertex_count; }

    void advance()
    {
        if (++offset > vertex_count)
            point = target;
        else
            geometry::copy_segment_point<Reverse1, Reverse2>(geometry1, geometry2, segment, offset, point);
    }
};

template <operation_type Target, bool Reverse1, bool Reverse2,
          typename Geometry1, typename Geometry2, typename Turns, typename Strategy>
continuation_order compare_continuations(Geometry1 const& g1, Geometry2 const& g2,
                                         Turns const& turns, Strategy const& strategy,
                                         turn_operation_id const& first, turn_operation_id const& second)
{
    using cursor = continuation_cursor<Reverse1, Reverse2, Geometry1, Geometry2, Turns, Strategy>;
    cursor a(g1, g2, turns, first), b(g1, g2, turns, second);
    auto const side = strategy.side();
    auto const position = strategy.segment_position();
    auto const points = strategy.points();
    auto current = turns[first.turn_index].point, previous = current;
    bool shared = false;

    for (;;)
    {
        auto const wait_at = [&](cursor& path)
        {
            while (points.equals(current, path.point))
            {
                if (path.at_turn()) return true;
                path.advance();
            }
            return false;
        };
        bool const at_a = wait_at(a), at_b = wait_at(b);
        if (at_a || at_b)
        {
            if (!shared) return continuation_order::separate;
            return at_a == at_b ? continuation_order::same
                                : at_a ? continuation_order::first : continuation_order::second;
        }

        int const cross = side.apply(current, a.point, b.point);
        int const order = cross == 0 ? position.apply(current, a.point, a.point, b.point) : 0;
        if (cross != 0 || (order > 0 && position.apply(current, a.point, current, b.point) >= 0))
        {
            if (!shared) return continuation_order::separate;
            int const a_side = side.apply(previous, current, a.point);
            int const b_side = side.apply(previous, current, b.point);
            bool const a_is_left = a_side == b_side ? cross < 0 : a_side > b_side;
            return a_is_left == (Target == operation_union)
                ? continuation_order::first : continuation_order::second;
        }

        // Advance both paths to the nearer point, even if it is interior to
        // the other path's segment. A turn is an event of the shared path.
        previous = current;
        current = order <= 0 ? a.point : b.point;
        shared = true;
        if (order <= 0 && !a.at_turn()) a.advance();
        if (order >= 0 && !b.at_turn()) b.advance();
    }
}

template <bool Reverse1, bool Reverse2, overlay_type OverlayType, typename Turns, typename Clusters,
          typename G1, typename G2, typename Strategy>
void prepare_continuations(Turns& turns, Clusters const& clusters,
                           G1 const& g1, G2 const& g2, Strategy const& strategy, std::false_type)
{
    get_properties_ahead<Reverse1, Reverse2>(turns, clusters, g1, g2, strategy);
}

template <bool Reverse1, bool Reverse2, overlay_type OverlayType, typename Turns, typename Clusters,
          typename G1, typename G2, typename Strategy>
void prepare_continuations(Turns& turns, Clusters const&,
                           G1 const& g1, G2 const& g2, Strategy const& strategy, std::true_type)
{
    constexpr auto target = operation_from_overlay<OverlayType>::value;
    using included = is_operation_included<target>;
    for (std::size_t i = 0; i < turns.size(); ++i)
    {
        auto& turn = turns[i];
        if (turn.discarded || !turn.both(operation_continue)) continue;
        auto const& a = turn.operations[0];
        auto const& b = turn.operations[1];
        if (a.enriched.travels_to_ip_index < 0 || b.enriched.travels_to_ip_index < 0
            || !included::apply(a) || !included::apply(b)) continue;
        turn.continuation = compare_continuations<target, Reverse1, Reverse2>(
            g1, g2, turns, strategy, {i, 0}, {i, 1});
    }
}

}}}}

#endif
