// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2012-2020 Barend Gehrels, Amsterdam, the Netherlands.
// Copyright (c) 2017 Adam Wulkiewicz, Lodz, Poland.

// This file was modified by Oracle on 2016-2022.
// Modifications copyright (c) 2016-2022 Oracle and/or its affiliates.
// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_BUFFER_TURN_IN_PIECE_VISITOR_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_BUFFER_TURN_IN_PIECE_VISITOR_HPP

#include <boost/geometry/core/assert.hpp>
#include <boost/geometry/core/config.hpp>

#include <boost/geometry/algorithms/comparable_distance.hpp>
#include <boost/geometry/algorithms/covered_by.hpp>
#include <boost/geometry/algorithms/equals.hpp>
#include <boost/geometry/algorithms/detail/disjoint/point_box.hpp>
#include <boost/geometry/algorithms/detail/disjoint/box_box.hpp>
#include <boost/geometry/algorithms/detail/dummy_geometries.hpp>
#include <boost/geometry/algorithms/detail/buffer/buffer_policies.hpp>
#include <boost/geometry/geometries/box.hpp>


namespace boost { namespace geometry
{

#ifndef DOXYGEN_NO_DETAIL

namespace detail { namespace buffer
{

template
<
    typename CsTag,
    typename Turns,
    typename Clusters,
    typename Pieces,
    typename DistanceStrategy,
    typename UmbrellaStrategy,
    typename OutsideHole

>
class turn_in_piece_visitor
{
    Turns& m_turns; // because partition is currently operating on const input only
    Clusters const& m_clusters;
    Pieces const& m_pieces; // to check for piece-type
    DistanceStrategy const& m_distance_strategy; // to check if point is on original or one_sided
    UmbrellaStrategy const& m_umbrella_strategy;
    OutsideHole const& m_outside_hole;

    template <typename Operation, typename Piece>
    inline bool skip(Operation const& op, Piece const& piece) const
    {
        if (op.piece_index == piece.index)
        {
            return true;
        }
        Piece const& pc = m_pieces[op.piece_index];
        if (pc.left_index == piece.index || pc.right_index == piece.index)
        {
            if (pc.type == strategy::buffer::buffered_flat_end)
            {
                // If it is a flat end, don't compare against its neighbor:
                // it will always be located on one of the helper segments
                return true;
            }
            if (pc.type == strategy::buffer::buffered_concave)
            {
                // If it is concave, the same applies: the IP will be
                // located on one of the helper segments
                return true;
            }
        }

        return false;
    }

    // Returns true if the turn is part of a cluster, and one of the other turns in the same
    // cluster is involved in the same piece as the operations in the turn.
    template <typename Turn, typename Piece>
    inline bool skip_by_same_cluster(Turn const& turn, Piece const& piece) const
    {
        auto it = m_clusters.find(turn.cluster_id);
        if (it == m_clusters.end())
        {
            return false;
        }

        for (auto const& index : it->second.turn_indices)
        {
            if (index == static_cast<signed_size_type>(turn.turn_index))
            {
                continue;
            }
            auto const& other_turn = m_turns[index];
            auto const& seg_id0 = other_turn.operations[0].seg_id;
            auto const& seg_id1 = other_turn.operations[1].seg_id;

            if (seg_id0.piece_index == piece.index
                || seg_id1.piece_index == piece.index)
            {
                // One of the other turns in the same cluster is an intersection
                // with the same piece.
                // Therefore, the turn under inspection cannot be within that piece.
                return true;
            }
        }
        return false;
    }

    template <typename NumericType>
    inline bool is_one_sided(NumericType const& left, NumericType const& right) const
    {
        static NumericType const zero = 0;
        return geometry::math::equals(left, zero)
            || geometry::math::equals(right, zero);
    }

    template <typename Point>
    inline bool has_zero_distance_at(Point const& point) const
    {
        if constexpr (UmbrellaStrategy::exact_predicates)
        {
            return m_distance_strategy.empty(strategy::buffer::buffer_side_left)
                || m_distance_strategy.empty(strategy::buffer::buffer_side_right);
        }
        else
        {
            return is_one_sided(m_distance_strategy.apply(point, point,
                    strategy::buffer::buffer_side_left),
                m_distance_strategy.apply(point, point,
                    strategy::buffer::buffer_side_right));
        }
    }

public:

    inline turn_in_piece_visitor(Turns& turns, Clusters const& clusters, Pieces const& pieces,
                                 DistanceStrategy const& distance_strategy,
                                 UmbrellaStrategy const& umbrella_strategy,
                                 OutsideHole const& outside_hole)
        : m_turns(turns)
        , m_clusters(clusters)
        , m_pieces(pieces)
        , m_distance_strategy(distance_strategy)
        , m_umbrella_strategy(umbrella_strategy)
        , m_outside_hole(outside_hole)
    {}

    template <typename Turn, typename Piece>
    inline bool apply(Turn const& turn, Piece const& piece)
    {
        if (! turn.is_traversable)
        {
            // Already handled
            return true;
        }

        if (piece.type == strategy::buffer::buffered_flat_end
            || piece.type == strategy::buffer::buffered_concave)
        {
            // Turns cannot be located within flat-end or concave pieces
            return true;
        }

        if (skip(turn.operations[0], piece) || skip(turn.operations[1], piece))
        {
            return true;
        }

        return apply(turn, piece, piece.m_piece_border);
    }

    template <typename Turn, typename Piece, typename Border>
    inline bool apply(Turn const& turn, Piece const& piece, Border const& border)
    {
        if (!turn_covered_by(turn, border.m_envelope, m_umbrella_strategy))
        {
            // Easy check: if turn is not in the (expanded) envelope
            return true;
        }

        if (piece.type == geometry::strategy::buffer::buffered_empty_side)
        {
            return true;
        }

        if (skip_by_same_cluster(turn, piece))
        {
            return true;
        }

        // Check if buffer is one-sided (at this point), because then a point
        // on the original border is not considered as within.
        bool const one_sided = has_zero_distance_at(turn.point);
        // Internal spikes also create flat caps, without setting the flags
        // used for the first and last pieces of a linestring.
        bool const is_flat_start = piece.is_flat_start
            || m_pieces[piece.left_index].type == strategy::buffer::buffered_flat_end;
        bool const is_flat_end = piece.is_flat_end
            || m_pieces[piece.right_index].type == strategy::buffer::buffered_flat_end;
        // Another linestring's endpoint does not expose this piece's interior.
        bool const is_linear_end_point = turn.is_linear_end_point
            && border.m_original_size > 0
            && ((is_flat_start && geometry::equals(turn.point,
                    border.m_originals[border.m_original_size - 1], m_umbrella_strategy))
                || (is_flat_end && geometry::equals(turn.point,
                    border.m_originals[0], m_umbrella_strategy)));

        bool const is_exposed_start = is_flat_start
            || m_pieces[piece.left_index].type == strategy::buffer::buffered_concave;
        bool const is_exposed_end = is_flat_end
            || m_pieces[piece.right_index].type == strategy::buffer::buffered_concave;

        auto const winding = get_winding<typename Border::coordinate_type, typename Turn::point_type>(
            m_umbrella_strategy, 0);
        typename decltype(winding)::state_type state;
        if (! border.point_on_piece(turn.point, one_sided,
                                    is_linear_end_point, state,
                                    is_exposed_start, is_exposed_end, winding))
        {
            return true;
        }

        // A piece filling a shrinking hole cannot cover turns outside that hole.
        if (state.is_inside() && !state.is_on_boundary()
            && !m_outside_hole(turn.point, piece.first_seg_id.multi_index))
        {
            Turn& mutable_turn = m_turns[turn.turn_index];
            mutable_turn.is_traversable = false;
        }

        return true;
    }

private:
    template <typename Coordinate, typename Point, typename S>
    static auto get_winding(S const& strategy, int) -> decltype(strategy.template buffer_winding<Point>())
    { return strategy.template buffer_winding<Point>(); }

    template <typename Coordinate, typename Point, typename S>
    static auto get_winding(S const&, long)
    { return geometry::strategy::buffer::turn_in_ring_winding<Coordinate>(); }
};


}} // namespace detail::buffer
#endif // DOXYGEN_NO_DETAIL


}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_BUFFER_TURN_IN_PIECE_VISITOR_HPP
