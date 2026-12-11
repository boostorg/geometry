// Boost.Geometry (aka GGL, Generic Geometry Library)
// Copyright (c) 2007-2015 Barend Gehrels, Amsterdam, the Netherlands.
// Copyright (c) 2008-2012 Bruno Lalande, Paris, France.
// Copyright (c) 2009-2012 Mateusz Loskot, London, UK.
// Copyright (c) 2014-2015 Adam Wulkiewicz, Lodz, Poland.
// Modifications copyright (c) 2013-2024 Oracle and/or its affiliates.
// Copyright (c) 2026 Tinko Bartels.
// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_SECTION_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_SECTION_HPP

#include <cstddef>

#include <boost/geometry/util/expand_by_epsilon.hpp>
#include <boost/geometry/core/access.hpp>
#include <boost/geometry/core/coordinate_dimension.hpp>
#include <boost/geometry/core/coordinate_type.hpp>
#include <boost/geometry/core/tag_cast.hpp>
#include <boost/geometry/geometries/segment.hpp>
#include <boost/geometry/strategies/cartesian/point_in_box.hpp>
#include <boost/geometry/util/convert_point_to_point.hpp>
#include <boost/geometry/util/math.hpp>
#include <boost/geometry/util/normalize_spheroidal_coordinates.hpp>
#include <boost/geometry/util/select_coordinate_type.hpp>
#include <boost/geometry/util/sequence.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

namespace section_detail
{


// Latitude is not monotone along a general spherical/geographic segment.
template <typename Point, typename DimensionVector, std::size_t Index,
          std::size_t Count,
          typename CastedCSTag = tag_cast_t<cs_tag_t<Point>, spherical_tag>>
struct get_direction_loop
{
    using dimension = typename util::sequence_element<Index, DimensionVector>::type;

    template <typename Segment>
    static inline void apply(Segment const& segment, int directions[Count])
    {
        auto const& c0 = geometry::get<0, dimension::value>(segment);
        auto const& c1 = geometry::get<1, dimension::value>(segment);
        directions[Index] = c1 > c0 ? 1 : c1 < c0 ? -1 : 0;
        get_direction_loop<Point, DimensionVector, Index + 1, Count, CastedCSTag>
            ::apply(segment, directions);
    }
};

template <typename Point, typename DimensionVector, std::size_t Count>
struct get_direction_loop<Point, DimensionVector, 0, Count, spherical_tag>
{
    template <typename Segment>
    static inline void apply(Segment const& segment, int directions[Count])
    {
        using coordinate = coordinate_type_t<Segment>;
        using units = geometry::detail::coordinate_system_units_t<Point>;
        coordinate const difference = math::longitude_distance_signed<units, coordinate>
            (geometry::get<0, 0>(segment), geometry::get<1, 0>(segment));
        coordinate const zero = coordinate();
        directions[0] = difference > zero ? 1 : difference < zero ? -1 : 0;
        get_direction_loop<Point, DimensionVector, 1, Count, spherical_tag>
            ::apply(segment, directions);
    }
};

template <typename Point, typename DimensionVector, std::size_t Count, typename CastedCSTag>
struct get_direction_loop<Point, DimensionVector, Count, Count, CastedCSTag>
{
    template <typename Segment>
    static inline void apply(Segment const&, int[Count]) {}
};

template <std::size_t Dimension, std::size_t Count>
struct check_duplicate_loop
{
    template <typename Segment>
    static inline bool apply(Segment const& segment)
    {
        return geometry::math::equals(geometry::get<0, Dimension>(segment),
                                                geometry::get<1, Dimension>(segment))
            && check_duplicate_loop<Dimension + 1, Count>::apply(segment);
    }
};

template <std::size_t Count>
struct check_duplicate_loop<Count, Count>
{
    template <typename Segment>
    static inline bool apply(Segment const&) { return true; }
};

template <std::size_t Dimension, typename Geometry,
          typename CastedCSTag = tag_cast_t<cs_tag_t<Geometry>, spherical_tag>>
struct preceding_check
{
    template <typename Point, typename Box>
    static inline bool apply(int dir, Point const& point, Box const&, Box const& other_box)
    {
        return (dir == 1 && get<Dimension>(point) < get<min_corner, Dimension>(other_box))
            || (dir == -1 && get<Dimension>(point) > get<max_corner, Dimension>(other_box));
    }
};

template <typename Geometry>
struct preceding_check<0, Geometry, spherical_tag>
{
    template <typename Point, typename Box>
    static inline bool apply(int dir, Point const& point, Box const& point_box, Box const& other_box)
    {
        using coordinate = typename select_coordinate_type<Point, Box>::type;
        using units = geometry::detail::coordinate_system_units_t<Point>;
        coordinate const zero = 0;
        coordinate const value = get<0>(point);
        coordinate const other_min = get<min_corner, 0>(other_box);
        coordinate const other_max = get<max_corner, 0>(other_box);
        bool const covered = strategy::within::detail::covered_by_range<Point, 0, spherical_tag>
            ::apply(value, other_min, other_max);
        if (covered)
        {
            return false;
        }
        if (dir == 1)
        {
            coordinate const difference = math::longitude_distance_signed<units, coordinate>(other_min, value);
            coordinate const box_difference = math::longitude_distance_signed<units, coordinate>
                (other_min, get<min_corner, 0>(point_box));
            return difference < zero && box_difference <= zero && box_difference <= difference;
        }
        if (dir == -1)
        {
            coordinate const difference = math::longitude_distance_signed<units, coordinate>(other_max, value);
            coordinate const box_difference = math::longitude_distance_signed<units, coordinate>
                (other_max, get<max_corner, 0>(point_box));
            return difference > zero && box_difference >= zero && difference <= box_difference;
        }
        return false;
    }
};

} // namespace section_detail

struct section_with_tolerance
{
    template <std::size_t Dimension, typename P, typename Q>
    static bool segments_disjoint(P const&, P const&, Q const&, Q const&) { return false; }

    template <typename Strategy, typename Iterator, typename Point>
    static void assign_point(Strategy const&, Iterator iterator, Point& point)
    {
        geometry::detail::conversion::convert_point_to_point(*iterator, point);
    }

    template <typename DimensionVector, typename Point>
    static inline void directions(Point const& previous, Point const& current, int* result)
    {
        model::referring_segment<Point const> const segment(previous, current);
        section_detail::get_direction_loop<Point, DimensionVector, 0,
            util::sequence_size<DimensionVector>::value>::apply(segment, result);
    }

    template <typename Point>
    static inline bool duplicate(Point const& previous, Point const& current)
    {
        model::referring_segment<Point const> const segment(previous, current);
        return section_detail::check_duplicate_loop<0, geometry::dimension<Point>::value>::apply(segment);
    }

    template <typename Box>
    static inline void expand_box(Box& box)
    {
        // Keep the section box conservative when coordinate comparisons use a tolerance.
        using coordinate = coordinate_type_t<Box>;
        static auto const epsilon = math::scaled_epsilon<coordinate>(1000);
        geometry::detail::expand_by_epsilon(box, epsilon);
    }

    template <std::size_t Dimension, typename Point, typename Box>
    static inline bool preceding(int dir, Point const& point, Box const& point_box, Box const& other_box)
    {
        return section_detail::preceding_check<Dimension, Box>::apply(dir, point, point_box, other_box);
    }
};

struct buffer_ring_section
{
    static constexpr std::size_t scan_axis = 0;

    template <typename Point>
    static auto prepare(Point const& point)
    {
        return geometry::get<scan_axis>(point);
    }

    template <typename Section, typename Coordinate>
    static bool overlaps(Section const& section, Coordinate const& query)
    {
        return !section.duplicate
            && query >= geometry::get<min_corner, scan_axis>(section.bounding_box)
            && query <= geometry::get<max_corner, scan_axis>(section.bounding_box);
    }

    template <typename Vertex, typename Coordinate>
    static bool past_query(int direction, Vertex const& vertex, Coordinate const& query)
    {
        Coordinate const coordinate = geometry::get<scan_axis>(vertex);
        // Winding counts half a crossing at each end of an edge. Do not
        // stop inside the tolerance used to recognize the shared endpoint.
        return ((direction == 1 && query < coordinate)
             || (direction == -1 && query > coordinate))
            && !math::equals(query, coordinate);
    }
};

}}}} // namespace boost::geometry::strategies::detail

#endif // BOOST_GEOMETRY_STRATEGIES_DETAIL_SECTION_HPP
