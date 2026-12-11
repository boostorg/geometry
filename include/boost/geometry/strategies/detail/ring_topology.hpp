// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_RING_TOPOLOGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_RING_TOPOLOGY_HPP

#include <type_traits>
#include <utility>

#include <boost/geometry/util/math.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Strategy>
using ring_topology_type = std::decay_t<decltype(std::declval<Strategy const&>().ring_topology())>;

struct area_ring_topology
{
    static constexpr bool use_area = true;
    static constexpr bool use_for_validity = false;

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

template <typename Point>
struct topological_ring_tag {};


}}}} // namespace boost::geometry::strategies::detail

#endif
