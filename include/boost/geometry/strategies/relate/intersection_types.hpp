// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_RELATE_INTERSECTION_TYPES_HPP
#define BOOST_GEOMETRY_STRATEGIES_RELATE_INTERSECTION_TYPES_HPP

#include <type_traits>

#include <boost/geometry/policies/robustness/segment_ratio.hpp>
#include <boost/geometry/strategies/intersection_result.hpp>

namespace boost { namespace geometry { namespace strategies { namespace relate { namespace services {


template <typename Strategy, typename Point, typename = void>
struct segment_ratio_type : geometry::segment_ratio_type<Point> {};

template <typename Strategy, typename Point>
struct segment_ratio_type<Strategy, Point, std::void_t<typename Strategy::segment_position_type>>
{
    using type = typename Strategy::segment_position_type;
};

template <typename Strategy, typename Point, typename = void>
struct intersection_result_type
{
    using type = geometry::segment_intersection_points<Point,
        typename segment_ratio_type<Strategy, Point>::type>;
};

template <typename Strategy, typename Point>
struct intersection_result_type<Strategy, Point,
    std::void_t<typename Strategy::template intersection_result_type<Point>>>
{
    using type = typename Strategy::template intersection_result_type<Point>;
};

// A search enclosure may be rounded outwards. Containment of a whole geometry
// needs its actual extrema instead of a conservative candidate-search box.
template <typename Strategy, typename Point, typename = void>
struct geometry_box_type { using type = typename Strategy::template box_type<Point>; };

template <typename Strategy, typename Point>
struct geometry_box_type<Strategy, Point,
    std::void_t<typename Strategy::template geometry_box_type<Point>>>
{
    using type = typename Strategy::template geometry_box_type<Point>;
};

}}}}} // namespace boost::geometry::strategies::relate::services

#endif
