// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_RING_TOPOLOGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_RING_TOPOLOGY_HPP

#include <boost/geometry/util/math.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

struct area_ring_topology
{
    template <typename Area>
    static int area_sign(Area const& area)
    {
        return area > 0 ? 1 : area < 0 ? -1 : 0;
    }

    // The stock parenting test treats near-zero areas as undetermined.
    template <typename Area>
    static int parenting_direction(Area const& area)
    {
        return math::larger(area, 0) ? 1 : math::smaller(area, 0) ? -1 : 0;
    }

    template <typename Area>
    static bool is_degenerate(Area const& area)
    {
        return math::equals(area, Area(0));
    }

    template <typename Area>
    static Area magnitude(Area const& area)
    {
        return math::abs(area);
    }
};

}}}} // namespace boost::geometry::strategies::detail

#endif
