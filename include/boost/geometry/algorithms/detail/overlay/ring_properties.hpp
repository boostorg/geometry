// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2007-2012 Barend Gehrels, Amsterdam, the Netherlands.

// This file was modified by Oracle on 2017-2022.
// Modifications copyright (c) 2017-2022 Oracle and/or its affiliates.
// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_RING_PROPERTIES_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_RING_PROPERTIES_HPP


#include <type_traits>
#include <vector>

#include <boost/geometry/algorithms/area.hpp>
#include <boost/geometry/algorithms/detail/ring_identifier.hpp>
#include <boost/geometry/algorithms/detail/point_on_border.hpp>
#include <boost/geometry/algorithms/detail/overlay/ring_topology.hpp>
#include <boost/geometry/strategies/detail/ring_topology.hpp>


namespace boost { namespace geometry
{


#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace overlay
{

template <typename Geometry, typename Strategy,
          bool = strategies::detail::ring_topology_type<Strategy>::use_area>
struct ring_measure_type : geometry::area_result<Geometry, Strategy> {};

template <typename Geometry, typename Strategy>
struct ring_measure_type<Geometry, Strategy, false>
{
    using type = typename strategies::detail::ring_topology_type<Strategy>::measure_type;
};

template <typename Point, typename AreaType>
struct ring_properties
{
    using point_type = Point;
    using area_type = AreaType;

    bool valid;

    // Filled by "select_rings"
    Point point;
    area_type area;

    // Filled by "update_ring_selection"
    bool reversed;

    // Filled/used by "assign_rings"
    bool discarded;
    ring_identifier parent;
    area_type parent_area;
    std::vector<ring_identifier> children;

    inline ring_properties()
        : valid(false)
        , area(area_type())
        , reversed(false)
        , discarded(false)
        , parent_area(-1)
    {}

    template <typename RingOrBox, typename Strategy>
    inline ring_properties(RingOrBox const& ring_or_box, Strategy const& strategy)
        : reversed(false)
        , discarded(false)
        , parent_area(-1)
    {
        this->area = geometry::area(ring_or_box, strategy);
        valid = geometry::point_on_border(this->point, ring_or_box);
    }

    inline area_type get_area() const
    {
        // Reversal changes the orientation of the stored signed measure only;
        // it neither recomputes coordinates nor decides whether a ring is degenerate.
        return reversed ? -area : area;
    }
};

template <typename OutputPoint, typename Point>
struct ring_properties<OutputPoint, strategies::detail::topological_ring_tag<Point>>
{
    using point_type = Point;

    bool valid = false;
    // Selection's range_in_geometry may skip the actual first range vertex.
    Point point;
    // Parenting uses a surviving boundary sample, excluding canceled spikes.
    Point boundary_point;
    int direction = 0;
    bool reversed = false;
    bool discarded = false;
    ring_identifier parent;
    std::vector<ring_identifier> children;

    ring_properties() = default;

    template <typename RingOrBox, typename Strategy>
    ring_properties(RingOrBox const& geometry, Strategy const& strategy)
    {
        auto const topology = strategy.ring_topology();
        auto const result = ring_topology::calculate_point_order(geometry, boundary_point, topology);
        valid = result.valid && ring_topology::first_boundary_point(
            geometry, point, topology, geometry::tag_t<RingOrBox>());
        direction = result.direction;
    }

    int effective_direction() const { return reversed ? -direction : direction; }
};

namespace ring_properties_detail
{
template <typename Properties>
struct is_topological : std::false_type {};

template <typename OutputPoint, typename Point>
struct is_topological<ring_properties<OutputPoint, strategies::detail::topological_ring_tag<Point>>>
    : std::true_type {};
} // namespace ring_properties_detail

}} // namespace detail::overlay
#endif // DOXYGEN_NO_DETAIL


}} // namespace boost::geometry


#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_RING_PROPERTIES_HPP
