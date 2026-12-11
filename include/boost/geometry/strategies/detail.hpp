// Boost.Geometry

// Copyright (c) 2020-2021, Oracle and/or its affiliates.

// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Licensed under the Boost Software License version 1.0.
// http://www.boost.org/users/license.html

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP

#include <cstddef>
#include <utility>
#include <boost/range/algorithm/reverse.hpp>


#include <boost/geometry/core/cs.hpp>
#include <boost/geometry/core/point_type.hpp>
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
#include <boost/geometry/views/box_view.hpp>


namespace boost { namespace geometry
{

namespace strategy { namespace intersection
{

template <typename Box, typename Point>
class liang_barsky;

}} // namespace strategy::intersection

namespace strategy { namespace buffer
{
template <typename CalculationType> struct buffer_winding_predicates;
template <typename CalculationType, typename Predicates> class turn_in_ring_winding;
}}

namespace strategies
{


#ifndef DOXYGEN_NO_DETAIL
namespace detail
{


struct umbrella_strategy
{
    using colocate_turns = std::true_type;
    using supports_direct_crossings = std::false_type;

    template <typename Iterator, typename Box>
    using section_point_type = geometry::point_type_t<Box>;

    template <typename Range>
    static void reverse_output_range(Range& range) { boost::reverse(range); }

    template <bool Reverse, typename Output, typename Source>
    static void set_output_edge(Output&, Source const&, std::ptrdiff_t) {}

    template <typename Strategy, typename A, typename B, typename Apply>
    static decltype(auto) with_operands(Strategy const& strategy, A const& a, B const& b, Apply&& run)
    {
        return std::forward<Apply>(run)(a, b, strategy);
    }

    template <typename Box, typename Point>
    static strategy::intersection::liang_barsky<Box, Point> clip(Box const& box)
    {
        return strategy::intersection::liang_barsky<Box, Point>(box);
    }

    template <typename Box>
    static geometry::box_view<Box> box_boundary(Box const& box) { return geometry::box_view<Box>(box); }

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

    template <typename Point>
    static auto buffer_winding()
    {
        using c = coordinate_type_t<Point>;
        return strategy::buffer::turn_in_ring_winding<c, strategy::buffer::buffer_winding_predicates<c>>{};
    }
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
    using umbrella_strategy::buffer_winding;
    using umbrella_strategy::clip;
    using umbrella_strategy::convert_output;
    using umbrella_strategy::ring_topology;
    using umbrella_strategy::section;
    using umbrella_strategy::colocate_turns;
    using umbrella_strategy::supports_direct_crossings;
    using umbrella_strategy::set_output_edge;
    using umbrella_strategy::reverse_output_range;
    using umbrella_strategy::section_point_type;
    using umbrella_strategy::with_operands;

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
    using umbrella_strategy::buffer_winding;
    using umbrella_strategy::clip;
    using umbrella_strategy::convert_output;
    using umbrella_strategy::ring_topology;
    using umbrella_strategy::section;
    using umbrella_strategy::colocate_turns;
    using umbrella_strategy::supports_direct_crossings;
    using umbrella_strategy::set_output_edge;
    using umbrella_strategy::reverse_output_range;
    using umbrella_strategy::section_point_type;
    using umbrella_strategy::with_operands;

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
    using umbrella_strategy::buffer_winding;
    using umbrella_strategy::clip;
    using umbrella_strategy::convert_output;
    using umbrella_strategy::ring_topology;
    using umbrella_strategy::section;
    using umbrella_strategy::colocate_turns;
    using umbrella_strategy::supports_direct_crossings;
    using umbrella_strategy::set_output_edge;
    using umbrella_strategy::reverse_output_range;
    using umbrella_strategy::section_point_type;
    using umbrella_strategy::with_operands;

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
