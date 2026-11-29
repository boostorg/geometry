// Boost.Geometry

// Copyright (c) 2026 Tinko Sebastian Bartels.

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GRAPH_CLUSTERED_DIFFERENCE_PATHS_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GRAPH_CLUSTERED_DIFFERENCE_PATHS_HPP

#include <set>
#include <type_traits>
#include <utility>

#include <boost/geometry/strategies/detail/direction_code.hpp>
#include <boost/geometry/strategies/detail/topology.hpp>
#include <boost/geometry/algorithms/detail/overlay/cluster_info.hpp>
#include <boost/geometry/algorithms/detail/overlay/copy_segment_point.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_ring.hpp>
#include <boost/geometry/algorithms/detail/overlay/segment_identifier.hpp>
#include <boost/geometry/algorithms/detail/signed_size_type.hpp>
#include <boost/geometry/algorithms/num_segments.hpp>
#include <boost/geometry/algorithms/detail/overlay/turn_info.hpp>
#include <boost/geometry/algorithms/detail/turns/compare_turns.hpp>
#include <boost/geometry/core/tag.hpp>

namespace boost { namespace geometry
{

#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace overlay
{

template
<
    bool Reverse1,
    bool Reverse2,
    typename Geometry1,
    typename Geometry2,
    typename Turns,
    typename Strategy
>
class clustered_difference_paths
{
    using turn_type = typename Turns::value_type;
    using point_type = typename turn_type::point_type;
    using side_strategy_type = decltype(std::declval<Strategy const&>().side());

public:
    clustered_difference_paths(Geometry1 const& geometry1, Geometry2 const& geometry2,
                               Turns& turns, Strategy const& strategy)
        : m_geometry1(geometry1)
        , m_geometry2(geometry2)
        , m_turns(turns)
        , m_intersection_strategy(strategy)
    {}

    void clear()
    {
        m_compensated_clusters.clear();
    }

    bool has_same_straight_path(turn_type const& turn,
                               side_strategy_type const& side_strategy) const
    {
        auto const target_index = turn.operations[0].enriched.travels_to_ip_index;
        if (target_index < 0)
        {
            return false;
        }
        auto const& target = m_turns[target_index];
        auto const topology = m_intersection_strategy.topology(m_intersection_strategy);
        if (target.cluster_id == turn.cluster_id
            || topology.same_direction_point(turn.point, target.point))
        {
            // Shared-target round trips can enclose different areas.
            return false;
        }
        return is_straight_path(turn.point, target.point, turn.operations[0], side_strategy)
            && is_straight_path(turn.point, target.point, turn.operations[1], side_strategy);
    }

    void use_direct_path(signed_size_type cluster_id, turn_type& turn)
    {
        auto& op0 = turn.operations[0];
        auto& op1 = turn.operations[1];

        // Both complete paths were proved straight. Traverse their
        // turn endpoints directly: copying a nearly coincident
        // source vertex as well can create a self-crossing detour.
        op0.enriched.travels_to_vertex_index = -1;
        op1.enriched.travels_to_vertex_index = -1;
        m_compensated_clusters.insert(cluster_id);
        auto const& target_turn = m_turns[op0.enriched.travels_to_ip_index];
        if (target_turn.is_clustered())
        {
            m_compensated_clusters.insert(target_turn.cluster_id);
        }
    }

    template <typename Clusters>
    void reanchor_clusters(Clusters& clusters)
    {
        for (auto const cluster_id : m_compensated_clusters)
        {
            colocate_on_source_vertex(clusters.at(cluster_id),
                stores_fraction<typename turn_type::segment_ratio_type>());
        }
    }

private:
    template <typename Geometry>
    static signed_size_type path_segment_count(Geometry const& geometry,
        segment_identifier const& seg_id)
    {
        return geometry::num_segments(get_ring<geometry::tag_t<Geometry>>::apply(
            ring_identifier(0, seg_id.multi_index, seg_id.ring_index), geometry));
    }

    void colocate_on_source_vertex(cluster_info const&, std::false_type) {}

    void colocate_on_source_vertex(cluster_info const& cluster, std::true_type)
    {
        if (cluster.turn_indices.empty())
        {
            return;
        }
        auto const topology = m_intersection_strategy.topology(m_intersection_strategy);
        auto const& cluster_point = m_turns[*cluster.turn_indices.begin()].point;
        point_type vertex;
        bool found = false;
        for (auto const index : cluster.turn_indices)
        {
            for (auto const& op : m_turns[index].operations)
            {
                // An exact endpoint ratio identifies an original source vertex;
                // an approximate endpoint fraction is not enough to reanchor it.
                namespace predicates = strategies::detail::topology_detail;
                auto const endpoint = predicates::exact_endpoint(op.fraction);
                if (endpoint == predicates::segment_endpoint::none)
                {
                    continue;
                }
                point_type candidate;
                geometry::copy_segment_point<Reverse1, Reverse2>(m_geometry1, m_geometry2,
                    op.seg_id, endpoint == predicates::segment_endpoint::first ? 0 : 1, candidate);
                if (! topology.same_direction_point(cluster_point, candidate))
                {
                    continue;
                }
                if (found && !predicates::same_source_vertex(candidate, vertex))
                {
                    // Distinct nearby source vertices do not define one anchor.
                    return;
                }
                vertex = candidate;
                found = true;
            }
        }
        if (found)
        {
            for (auto const index : cluster.turn_indices)
            {
                m_turns[index].point = vertex;
            }
        }
    }

    template <typename Op>
    static bool usable_position(Op const& op, std::true_type)
    {
        return strategies::detail::topology_detail::usable_position(op.fraction);
    }

    template <typename Op>
    static bool usable_position(Op const&, std::false_type) { return true; }

    template <typename Op>
    bool ahead(Op const& op, Op const& other, point_type const&, point_type const&, std::true_type) const
    { return op.fraction < other.fraction; }

    template <typename Op>
    bool ahead(Op const& op, Op const&, point_type const& from, point_type const& to, std::false_type) const
    {
        return detail::turns::compare_on_segment<Reverse1, Reverse2, point_type>(
            m_geometry1, m_geometry2, op.seg_id, from, to, m_intersection_strategy) < 0;
    }

    template <typename Operation>
    bool is_straight_path(point_type const& from, point_type const& to,
        Operation const& op, side_strategy_type const& side_strategy) const
    {
        auto const to_vertex = op.enriched.travels_to_vertex_index;
        if (to_vertex < 0)
        {
            return false;
        }

        auto const& target = m_turns[op.enriched.travels_to_ip_index];
        bool target_on_segment = false;
        auto const topology = m_intersection_strategy.topology(m_intersection_strategy);
        using has_fraction = stores_fraction<typename Operation::segment_ratio_type>;
        for (auto const& target_op : target.operations)
        {
            if (ring_id_by_seg_id(op.seg_id) != ring_id_by_seg_id(target_op.seg_id)
                || ! usable_position(target_op, has_fraction()))
            {
                continue;
            }
            point_type start, end;
            geometry::copy_segment_points<Reverse1, Reverse2>(m_geometry1, m_geometry2,
                target_op.seg_id, start, end);
            target_on_segment = topology.same_direction_point(to, start)
                || topology.same_direction_point(to, end)
                || (strategies::detail::direction_code(start, end, to, m_intersection_strategy) <= 0
                    && strategies::detail::direction_code(end, start, to, m_intersection_strategy) <= 0);
            if (target_on_segment)
            {
                break;
            }
        }
        if (! target_on_segment)
        {
            // A displaced intersection beyond its original finite segment
            // cannot be the endpoint of a genuine straight continuation.
            return false;
        }

        if (to_vertex == op.seg_id.segment_index)
        {
            for (auto const& target_op : target.operations)
            {
                if (target_op.seg_id == op.seg_id && ahead(op, target_op, from, to, has_fraction()))
                {
                    // The target is ahead on the same segment, without vertices.
                    return true;
                }
            }
        }

        auto const segment_count = op.seg_id.source_index == 0
            ? path_segment_count(m_geometry1, op.seg_id)
            : path_segment_count(m_geometry2, op.seg_id);
        auto vertex_count = to_vertex - op.seg_id.segment_index;
        if (vertex_count <= 0)
        {
            vertex_count += segment_count;
        }

        point_type previous = from;
        for (signed_size_type offset = 1; offset <= vertex_count; ++offset)
        {
            point_type point;
            geometry::copy_segment_point<Reverse1, Reverse2>(m_geometry1, m_geometry2,
                op.seg_id, offset, point);
            if (topology.same_direction_point(previous, point))
            {
                // A source vertex and its clustered turn can differ slightly.
                continue;
            }
            if (topology.same_direction_point(point, to))
            {
                point = to;
            }
            if (topology.same_direction_point(previous, to)
                || side_strategy.apply(from, to, point) != 0
                || strategies::detail::direction_code(to, previous, point, m_intersection_strategy) > 0
                || strategies::detail::direction_code(previous, to, point, m_intersection_strategy) > 0)
            {
                // The path must advance along the common segment, including
                // collinear subdivisions, without detours or backtracking.
                return false;
            }
            previous = point;
        }
        return true;
    }

    Geometry1 const& m_geometry1;
    Geometry2 const& m_geometry2;
    Turns& m_turns;
    Strategy const& m_intersection_strategy;
    std::set<signed_size_type> m_compensated_clusters;
};

}} // namespace detail::overlay
#endif // DOXYGEN_NO_DETAIL

}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GRAPH_CLUSTERED_DIFFERENCE_PATHS_HPP
