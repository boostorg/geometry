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

#include <boost/geometry/algorithms/detail/direction_code.hpp>
#include <boost/geometry/strategies/detail/approximately_equals.hpp>
#include <boost/geometry/algorithms/detail/overlay/cluster_info.hpp>
#include <boost/geometry/algorithms/detail/overlay/copy_segment_point.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_ring.hpp>
#include <boost/geometry/algorithms/detail/overlay/segment_identifier.hpp>
#include <boost/geometry/algorithms/detail/signed_size_type.hpp>
#include <boost/geometry/algorithms/num_segments.hpp>
#include <boost/geometry/core/access.hpp>
#include <boost/geometry/core/coordinate_type.hpp>
#include <boost/geometry/core/tag.hpp>
#include <boost/geometry/util/select_most_precise.hpp>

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
    using ct_type = typename geometry::select_most_precise
        <
            geometry::coordinate_type_t<point_type>,
            double
        >::type;

public:
    clustered_difference_paths(Geometry1 const& geometry1, Geometry2 const& geometry2,
                               Turns& turns)
        : m_geometry1(geometry1)
        , m_geometry2(geometry2)
        , m_turns(turns)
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
        static ct_type const tolerance
            = strategies::detail::common_approximately_equals_epsilon_multiplier<ct_type>::value();
        if (target.cluster_id == turn.cluster_id
            || strategies::detail::approximately_equals(turn.point, target.point, tolerance))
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
            colocate_on_source_vertex(clusters.at(cluster_id));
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

    void colocate_on_source_vertex(cluster_info const& cluster)
    {
        if (cluster.turn_indices.empty())
        {
            return;
        }
        static ct_type const tolerance
            = strategies::detail::common_approximately_equals_epsilon_multiplier<ct_type>::value();
        auto const& cluster_point = m_turns[*cluster.turn_indices.begin()].point;
        point_type vertex;
        bool found = false;
        for (auto const index : cluster.turn_indices)
        {
            for (auto const& op : m_turns[index].operations)
            {
                using ratio_type = typename std::decay<decltype(op.fraction)>::type;
                typename ratio_type::int_type const zero(0);
                if (op.fraction.denominator() == zero)
                {
                    continue;
                }
                // An exact endpoint ratio identifies an original source vertex;
                // an approximate endpoint fraction is not enough to reanchor it.
                bool const at_start = op.fraction.numerator() == zero;
                bool const at_end = op.fraction.numerator() == op.fraction.denominator();
                if (! at_start && ! at_end)
                {
                    continue;
                }
                point_type candidate;
                geometry::copy_segment_point<Reverse1, Reverse2>(m_geometry1, m_geometry2,
                    op.seg_id, at_start ? 0 : 1, candidate);
                if (! strategies::detail::approximately_equals(cluster_point, candidate, tolerance))
                {
                    continue;
                }
                if (found && (geometry::get<0>(candidate) != geometry::get<0>(vertex)
                    || geometry::get<1>(candidate) != geometry::get<1>(vertex)))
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
        static ct_type const tolerance
            = strategies::detail::common_approximately_equals_epsilon_multiplier<ct_type>::value();
        using cs_tag = typename Strategy::cs_tag;
        for (auto const& target_op : target.operations)
        {
            using ratio_type = typename std::decay<decltype(target_op.fraction)>::type;
            typename ratio_type::int_type const zero(0);
            if (ring_id_by_seg_id(op.seg_id) != ring_id_by_seg_id(target_op.seg_id)
                || target_op.fraction.denominator() == zero
                || (! target_op.fraction.on_segment()
                    && ! target_op.fraction.is_zero() && ! target_op.fraction.is_one()))
            {
                continue;
            }
            point_type start, end;
            geometry::copy_segment_points<Reverse1, Reverse2>(m_geometry1, m_geometry2,
                target_op.seg_id, start, end);
            target_on_segment = strategies::detail::approximately_equals(to, start, tolerance)
                || strategies::detail::approximately_equals(to, end, tolerance)
                || (detail::direction_code<cs_tag>(start, end, to) <= 0
                    && detail::direction_code<cs_tag>(end, start, to) <= 0);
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
                if (target_op.seg_id == op.seg_id && op.fraction < target_op.fraction)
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
            if (strategies::detail::approximately_equals(previous, point, tolerance))
            {
                // A source vertex and its clustered turn can differ slightly.
                continue;
            }
            if (strategies::detail::approximately_equals(point, to, tolerance))
            {
                point = to;
            }
            if (strategies::detail::approximately_equals(previous, to, tolerance)
                || side_strategy.apply(from, to, point) != 0
                || detail::direction_code<cs_tag>(to, previous, point) > 0
                || detail::direction_code<cs_tag>(previous, to, point) > 0)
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
    std::set<signed_size_type> m_compensated_clusters;
};

}} // namespace detail::overlay
#endif // DOXYGEN_NO_DETAIL

}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GRAPH_CLUSTERED_DIFFERENCE_PATHS_HPP
