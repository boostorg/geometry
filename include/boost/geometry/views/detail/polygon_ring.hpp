// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_VIEWS_DETAIL_POLYGON_RING_HPP
#define BOOST_GEOMETRY_VIEWS_DETAIL_POLYGON_RING_HPP

#include <cstddef>
#include <iterator>

#include <boost/range/begin.hpp>
#include <boost/geometry/core/exterior_ring.hpp>
#include <boost/geometry/core/interior_rings.hpp>

namespace boost { namespace geometry { namespace detail
{

template <typename Polygon, typename Visit>
inline decltype(auto) visit_polygon_ring(Polygon const& polygon, std::ptrdiff_t index, Visit const& visit)
{
    if (index < 0) return visit(geometry::exterior_ring(polygon));
    auto&& holes = geometry::interior_rings(polygon);
    auto it = boost::begin(holes);
    std::advance(it, index);
    return visit(*it);
}

}}} // namespace boost::geometry::detail

#endif
