// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2007-2012 Barend Gehrels, Amsterdam, the Netherlands.

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_DEBUG_TURN_INFO_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_DEBUG_TURN_INFO_HPP

#include <boost/geometry/algorithms/detail/overlay/turn_info.hpp>

#if defined(BOOST_GEOMETRY_DEBUG_TRAVERSE_GRAPH)
#include <ostream>
#include <type_traits>
#include <boost/geometry/geometries/point.hpp>
#include <boost/geometry/geometries/ring.hpp>
#include <boost/geometry/io/wkt/wkt.hpp>
#endif


namespace boost { namespace geometry
{

inline char method_char(detail::overlay::method_type const& method)
{
    using namespace detail::overlay;
    switch(method)
    {
        case method_none : return '-';
        case method_disjoint : return 'd';
        case method_crosses : return 'i';
        case method_touch : return 't';
        case method_touch_interior : return 'm';
        case method_collinear : return 'c';
        case method_equal : return 'e';
        case method_start : return 's';
        case method_error : return '!';
        default : return '?';
    }
}

inline char operation_char(detail::overlay::operation_type const& operation)
{
    using namespace detail::overlay;
    switch(operation)
    {
        case operation_none : return '-';
        case operation_union : return 'u';
        case operation_intersection : return 'i';
        case operation_blocked : return 'x';
        case operation_continue : return 'c';
        case operation_opposite : return 'o';
        default : return '?';
    }
}

#if defined(BOOST_GEOMETRY_DEBUG_TRAVERSE_GRAPH)
namespace detail { namespace overlay
{

template <typename Geometry, typename Strategy>
void write_graph_wkt(std::ostream& stream, Geometry const& geometry,
                     Strategy const&, std::false_type, geometry::tag_t<Geometry>)
{
    stream << geometry::wkt(geometry);
}

using graph_diagnostic_point = model::point<double, 2, cs::cartesian>;

template <typename Point, typename Strategy>
void write_graph_wkt(std::ostream& stream, Point const& point,
                     Strategy const& strategy, std::true_type, point_tag = {})
{
    graph_diagnostic_point native;
    strategy.output().point_output(point, native);
    stream << geometry::wkt(native);
}

template <typename Ring, typename Strategy>
void write_graph_wkt(std::ostream& stream, Ring const& ring,
                     Strategy const& strategy, std::true_type, ring_tag)
{
    model::ring<graph_diagnostic_point, geometry::point_order<Ring>::value == clockwise,
                                       geometry::closure<Ring>::value == closed> native;
    auto const output = strategy.output();
    for (auto const& vertex : ring)
    {
        native.emplace_back();
        output.point_output(vertex, native.back());
    }
    stream << geometry::wkt(native);
}

}} // namespace detail::overlay
#endif

}} // namespace boost::geometry


#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_DEBUG_TURN_INFO_HPP
