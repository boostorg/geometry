// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2019-2019 Barend Gehrels, Amsterdam, the Netherlands.

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_VIEWS_DETAIL_SEGMENT_AS_SUBRANGE_HPP
#define BOOST_GEOMETRY_VIEWS_DETAIL_SEGMENT_AS_SUBRANGE_HPP


#include <cstddef>
#include <type_traits>

#include <boost/geometry/algorithms/detail/assign_indexed_point.hpp>
#include <boost/geometry/core/point_type.hpp>
#include <boost/geometry/geometries/pointing_segment.hpp>

namespace boost { namespace geometry
{

#ifndef DOXYGEN_NO_DETAIL
namespace detail
{

template <typename Segment>
struct segment_as_subrange
{
    explicit segment_as_subrange(Segment const& s)
    {
        detail::assign_point_from_index<0>(s, m_p1);
        detail::assign_point_from_index<1>(s, m_p2);
    }

    using point_type = geometry::point_type_t<Segment>;

    point_type const& at(std::size_t index) const
    {
        return index == 0 ? m_p1 : m_p2;
    }

    static inline bool is_last_segment()
    {
        return true;
    }

    point_type m_p1, m_p2;
};

template <typename Point>
struct segment_as_subrange<model::pointing_segment<Point>>
{
    using point_type = typename std::remove_const<Point>::type;

    explicit segment_as_subrange(model::pointing_segment<Point> const& segment)
        : m_segment(segment)
    {}

    point_type const& at(std::size_t index) const
    {
        return *(index == 0 ? m_segment.first : m_segment.second);
    }

    static constexpr bool is_last_segment() { return true; }

    model::pointing_segment<Point> const& m_segment;
};

} // namespace detail
#endif // DOXYGEN_NO_DETAIL

}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_VIEWS_DETAIL_SEGMENT_AS_SUBRANGE_HPP
