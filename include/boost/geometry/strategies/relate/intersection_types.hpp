// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_RELATE_INTERSECTION_TYPES_HPP
#define BOOST_GEOMETRY_STRATEGIES_RELATE_INTERSECTION_TYPES_HPP

#include <type_traits>

#include <boost/type_traits/make_void.hpp>

#include <boost/geometry/core/coordinate_type.hpp>
#include <boost/geometry/geometries/box.hpp>
#include <boost/geometry/policies/robustness/segment_ratio.hpp>
#include <boost/geometry/strategies/intersection_result.hpp>

namespace boost { namespace geometry { namespace strategies { namespace relate { namespace services {


template <typename Strategy, typename Point, typename = void>
struct intersection_point_type { using type = Point; };

template <typename Strategy, typename Point>
struct intersection_point_type<Strategy, Point,
    boost::void_t<typename Strategy::template intersection_point_type<Point>>>
{
    using type = typename Strategy::template intersection_point_type<Point>;
};

template <typename Strategy, typename Point, typename = void>
struct segment_ratio_type { using type = typename geometry::segment_ratio_type<Point>::type; };

template <typename Strategy, typename Point>
struct segment_ratio_type<Strategy, Point, boost::void_t<typename Strategy::segment_position_type>>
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
    boost::void_t<typename Strategy::template intersection_result_type<Point>>>
{
    using type = typename Strategy::template intersection_result_type<Point>;
};

template <typename Strategy, typename Collection>
struct overlay_output_type
{
    using type = Collection;
};

template <typename Strategy, typename Point>
struct box_type
{
    using type = model::box<Point>;
};

template <typename Strategy>
struct verify_turn_contacts : std::true_type {};

}}}}} // namespace boost::geometry::strategies::relate::services

#endif
