// Boost.Geometry

// Copyright (c) 2020-2021, Oracle and/or its affiliates.

// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Licensed under the Boost Software License version 1.0.
// http://www.boost.org/users/license.html

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_HPP


#include <utility>
#include <boost/range/algorithm/reverse.hpp>
#include <boost/geometry/core/coordinate_type.hpp>
#include <boost/geometry/core/cs.hpp>
#include <boost/geometry/geometries/box.hpp>
#include <boost/geometry/strategies/detail/box_intersection.hpp>
#include <boost/geometry/strategies/detail/box_topology.hpp>
#include <boost/geometry/strategies/detail/buffer_corner.hpp>
#include <boost/geometry/strategies/detail/output.hpp>
#include <boost/geometry/strategies/detail/section.hpp>
#include <boost/geometry/strategies/detail/topology.hpp>
#include <boost/geometry/strategies/geographic/parameters.hpp>
#include <boost/geometry/strategies/spherical/get_radius.hpp>
#include <boost/geometry/srs/sphere.hpp>
#include <boost/geometry/srs/spheroid.hpp>
#include <boost/geometry/util/type_traits.hpp>


namespace boost { namespace geometry
{


namespace strategies
{


#ifndef DOXYGEN_NO_DETAIL
namespace detail
{


// Local storage is valid only when no turn point outlives its container.
enum class turn_storage { operation, local };

struct umbrella_strategy : buffer_corner
{
    // Certified side and contact predicates agree on exact collinearity.
    static constexpr bool exact_predicates = false;
    static constexpr bool assumes_simplicity = false;
    static constexpr bool supports_direct_crossings = false;
    // Search padding and signed-measure equality, independent of clustering.
    static constexpr bool uses_overlay_tolerance = true;

    template <typename Point> using intersection_point_type = Point;
    template <typename Point> using comparable_distance_type = geometry::coordinate_type_t<Point>;
    template <typename Geometry> using overlay_geometry_type = Geometry;
    template <typename Point> using box_type = model::box<Point>;

    template <typename Container, turn_storage = turn_storage::operation>
    static Container make_turn_container() { return {}; }

    template <typename Strategy, typename A, typename B, typename Apply>
    static decltype(auto) with_operands(Strategy const& strategy, A const& a, B const& b, Apply&& apply)
    {
        return std::forward<Apply>(apply)(a, b, strategy);
    }

    template <typename Strategy>
    static auto topology(Strategy const& strategy)
    {
        return tolerance_based_topology<Strategy>(strategy);
    }

    static section_with_tolerance section() { return {}; }
    static legacy_clustering clustering() { return {}; }
    static identity_output output() { return {}; }
    static coordinate_box_intersection box_intersection() { return {}; }
    static coordinate_box_topology box_topology() { return {}; }

    template <bool Reverse1, bool Reverse2, typename Range, typename A, typename B, typename Identifier>
    static void prepare_output_edge(Range&, A const&, B const&, Identifier const&) {}

    template <typename Range>
    static void reverse_range(Range& range) { boost::reverse(range); }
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
class spherical_base : public umbrella_strategy
{
protected:
    typedef typename strategy_detail::get_radius
        <
            RadiusTypeOrSphere
        >::type radius_type;

public:
    using cs_tag = spherical_tag;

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
class spherical_base<void> : public umbrella_strategy
{
protected:
    typedef double radius_type;

public:
    using cs_tag = spherical_tag;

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
class geographic_base : public umbrella_strategy
{
public:
    using cs_tag = geographic_tag;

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
