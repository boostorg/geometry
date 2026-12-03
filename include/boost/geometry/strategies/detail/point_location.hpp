// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_POINT_LOCATION_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_POINT_LOCATION_HPP

#include <boost/geometry/algorithms/detail/within/point_in_geometry.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

enum class location { exterior = -1, boundary = 0, interior = 1 };

template <typename Strategy>
class point_location
{
    template <typename S, typename Point, typename Geometry>
    static auto apply(S const& strategy, Point const& point, Geometry const& geometry, int)
        -> decltype(strategy.location().locate(point, geometry))
    {
        return strategy.location().locate(point, geometry);
    }

    template <typename S, typename Point, typename Geometry>
    static location apply(S const& strategy, Point const& point, Geometry const& geometry, long)
    {
        auto const code = geometry::detail::within::point_in_geometry(point, geometry, strategy);
        return code < 0 ? location::exterior : code > 0 ? location::interior : location::boundary;
    }

public:
    explicit point_location(Strategy const& strategy) : m_strategy(strategy) {}

    template <typename Point, typename Geometry>
    location locate(Point const& point, Geometry const& geometry) const
    {
        return apply(m_strategy, point, geometry, 0);
    }

private:
    Strategy const& m_strategy;
};

}}}}

#endif
