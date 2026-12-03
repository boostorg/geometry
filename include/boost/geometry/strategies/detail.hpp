// Boost.Geometry

// Copyright (c) 2020-2021, Oracle and/or its affiliates.

// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Licensed under the Boost Software License version 1.0.
// http://www.boost.org/users/license.html

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP


#include <boost/geometry/core/cs.hpp>
#include <boost/geometry/strategies/detail/box_intersection.hpp>
#include <boost/geometry/strategies/detail/box_topology.hpp>
#include <boost/geometry/strategies/detail/buffer_corner.hpp>
#include <boost/geometry/strategies/detail/clustering.hpp>
#include <boost/geometry/strategies/detail/ring_topology.hpp>
#include <boost/geometry/strategies/detail/section.hpp>
#include <boost/geometry/strategies/geographic/parameters.hpp>
#include <boost/geometry/strategies/spherical/get_radius.hpp>
#include <boost/geometry/srs/sphere.hpp>
#include <boost/geometry/srs/spheroid.hpp>
#include <boost/geometry/util/type_traits.hpp>
#include <boost/geometry/util/expand_by_epsilon.hpp>


namespace boost { namespace geometry
{

namespace strategy { namespace intersection
{

template <typename Box, typename Point>
class liang_barsky;

}} // namespace strategy::intersection

namespace strategies
{


#ifndef DOXYGEN_NO_DETAIL
namespace detail
{


struct umbrella_strategy
{
    template <typename Box, typename Point>
    static strategy::intersection::liang_barsky<Box, Point> clip(Box const& box)
    {
        return strategy::intersection::liang_barsky<Box, Point>(box);
    }

    template <typename Input, typename Output>
    static inline void convert_output(Input const& input, Output& output);

    static coordinate_box_intersection box_intersection() { return {}; }
    static coordinate_box_topology box_topology() { return {}; }
    static sweep_clustering clustering() { return {}; }
    static buffer_corner_intersection buffer_corner() { return {}; }
    static area_ring_topology ring_topology() { return {}; }
    static section_with_tolerance section() { return {}; }
    static buffer_ring_section buffer_section() { return {}; }

    template <typename Box>
    static void expand_search_envelope(Box& box) { geometry::detail::expand_by_epsilon(box); }
};


struct not_implemented {};


template <typename Strategy>
struct is_umbrella_strategy
{
    static const bool value = std::is_base_of<umbrella_strategy, Strategy>::value;
};


struct cartesian_base : umbrella_strategy
{
    using cs_tag = cartesian_tag;
};

template <typename RadiusTypeOrSphere>
class spherical_base : umbrella_strategy
{
protected:
    typedef typename strategy_detail::get_radius
        <
            RadiusTypeOrSphere
        >::type radius_type;

public:
    using cs_tag = spherical_tag;
    using umbrella_strategy::box_intersection;
    using umbrella_strategy::box_topology;
    using umbrella_strategy::clustering;
    using umbrella_strategy::buffer_corner;
    using umbrella_strategy::buffer_section;
    using umbrella_strategy::expand_search_envelope;
    using umbrella_strategy::clip;
    using umbrella_strategy::convert_output;
    using umbrella_strategy::ring_topology;
    using umbrella_strategy::section;

    spherical_base()
        : m_radius(1.0)
    {}

    template <typename RadiusOrSphere>
    explicit spherical_base(RadiusOrSphere const& radius_or_sphere)
        : m_radius(strategy_detail::get_radius
            <
                RadiusOrSphere
            >::apply(radius_or_sphere))
    {}

    srs::sphere<radius_type> model() const
    {
        return srs::sphere<radius_type>(m_radius);
    }

protected:
    radius_type const& radius() const
    {
        return m_radius;
    }

    radius_type m_radius;
};

template <>
class spherical_base<void> : umbrella_strategy
{
protected:
    typedef double radius_type;

public:
    using cs_tag = spherical_tag;
    using umbrella_strategy::box_intersection;
    using umbrella_strategy::box_topology;
    using umbrella_strategy::clustering;
    using umbrella_strategy::buffer_corner;
    using umbrella_strategy::buffer_section;
    using umbrella_strategy::expand_search_envelope;
    using umbrella_strategy::clip;
    using umbrella_strategy::convert_output;
    using umbrella_strategy::ring_topology;
    using umbrella_strategy::section;

    srs::sphere<radius_type> model() const
    {
        return srs::sphere<radius_type>(1.0);
    }

protected:
    radius_type radius() const
    {
        return 1.0;
    }
};

template <typename Spheroid>
class geographic_base : umbrella_strategy
{
public:
    using cs_tag = geographic_tag;
    using umbrella_strategy::box_intersection;
    using umbrella_strategy::box_topology;
    using umbrella_strategy::clustering;
    using umbrella_strategy::buffer_corner;
    using umbrella_strategy::buffer_section;
    using umbrella_strategy::expand_search_envelope;
    using umbrella_strategy::clip;
    using umbrella_strategy::convert_output;
    using umbrella_strategy::ring_topology;
    using umbrella_strategy::section;

    geographic_base()
        : m_spheroid()
    {}

    explicit geographic_base(Spheroid const& spheroid)
        : m_spheroid(spheroid)
    {}

    Spheroid model() const
    {
        return m_spheroid;
    }

protected:
    Spheroid m_spheroid;
};


} // namespace detail
#endif // DOXYGEN_NO_DETAIL


} // namespace strategies


}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP
