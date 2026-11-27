// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_POINT_LOCATION_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_POINT_LOCATION_HPP

#include <boost/geometry/algorithms/detail/within/point_in_geometry.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

enum class location { exterior = -1, boundary = 0, interior = 1 };

template <typename Strategy>
struct point_location
{
    Strategy const& strategy;

    template <typename Point, typename Geometry>
    location locate(Point const& point, Geometry const& geometry) const
    {
        auto const code = geometry::detail::within::point_in_geometry(point, geometry, strategy);
        return code < 0 ? location::exterior : code > 0 ? location::interior : location::boundary;
    }
};

template <typename Strategy, typename Point, typename Geometry>
auto locate(Strategy const& strategy, Point const& point, Geometry const& geometry, int)
    -> decltype(strategy.location().locate(point, geometry))
{ return strategy.location().locate(point, geometry); }

template <typename Strategy, typename Point, typename Geometry>
location locate(Strategy const& strategy, Point const& point, Geometry const& geometry, long)
{ return point_location<Strategy>{strategy}.locate(point, geometry); }

}}}} // namespace boost::geometry::strategies::detail

#endif
