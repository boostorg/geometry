// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_RING_TOPOLOGY_STRATEGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_RING_TOPOLOGY_STRATEGY_HPP

#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>

#include <boost/range/iterator.hpp>
#include <boost/geometry/core/coordinate_type.hpp>
#include <boost/geometry/core/tag.hpp>
#include <boost/geometry/core/tags.hpp>
#include <boost/geometry/strategies/cartesian/exact/midpoint_query.hpp>
#include <boost/geometry/strategies/cartesian/exact/coordinate_comparison.hpp>
#include <boost/geometry/strategies/cartesian/exact/orientation.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_operands.hpp>
#include <boost/geometry/strategies/detail/ring_topology.hpp>
#include <boost/geometry/views/detail/iterator_point_view.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

namespace ring_topology_detail
{

template <typename Point, typename Iterator>
inline Point from_iterator(Iterator const& iterator, std::true_type)
{
    return Point::from_iterator(iterator);
}

template <typename Point, typename Iterator>
inline Point from_iterator(Iterator const& iterator, std::false_type)
{
    return Point(iterator);
}

template <typename Geometry, typename Tag = geometry::tag_t<Geometry>>
struct boundary_point_type;

template <typename Box>
struct boundary_point_type<Box, box_tag>
{
    using type = source_geometry_detail::indexed_access<Box>;
};

template <typename Ring>
struct boundary_point_type<Ring, ring_tag>
{
    using iterator = typename boost::range_iterator<Ring const>::type;
    using input = typename std::iterator_traits<iterator>::value_type;
    using type = std::conditional_t<!record_point<input>::value,
        geometry::detail::iterator_point_view<iterator>, input>;
};

template <typename Polygon>
struct boundary_point_type<Polygon, polygon_tag>
{
    using ranges = source_geometry_detail::polygon_ranges<Polygon>;
    static_assert(ranges::stable, "Exact rings require stable, common boundary iterators");
    using type = typename boundary_point_type<typename ranges::exterior_type, ring_tag>::type;
};

} // namespace ring_topology_detail

template <typename OperationTypes>
struct ring_topology
{
    using coordinate_type = typename OperationTypes::coordinate_type;
    using measure_type = topological_ring_tag<typename OperationTypes::point_type>;
    static constexpr bool use_area = false;
    static constexpr bool use_for_validity = true;

    template <typename Geometry>
    using point_type = typename ring_topology_detail::boundary_point_type<Geometry>::type;

    template <typename Ring>
    using prefer_cycle_certificate = std::integral_constant<bool, !record_point<geometry::point_type_t<Ring>>::value>;

    template <typename Point, typename Iterator>
    static Point vertex(Iterator const& iterator)
    {
        return ring_topology_detail::from_iterator<Point>(iterator, record_point<Point>{});
    }

    template <typename Box>
    static point_type<Box> corner(Box const& box, std::size_t index)
    {
        return {box, index};
    }

    template <typename Source, typename Types>
    static void assign(Source const& source, point_ref<Types>& target)
    {
        target = point_ref<Types>::borrow(source);
    }

    template <typename Source, typename Point>
    static void assign(Source const& source, Point& target)
    {
        target = source;
    }

    template <std::size_t D, typename A, typename B>
    static int compare(A const& a, B const& b)
    {
        return static_compare_coordinate<D, coordinate_type>(a, b);
    }

    template <typename A, typename B>
    static int compare(A const& a, B const& b)
    {
        return static_compare_points<coordinate_type>(a, b);
    }

    template <typename A, typename B>
    static bool equal(A const& a, B const& b)
    {
        return static_equal_points<coordinate_type>(a, b);
    }

    template <typename A, typename B, typename P>
    static int side(A const& a, B const& b, P const& p)
    {
        return static_orientation<coordinate_type>(a, b, p);
    }

    template <typename A, typename B, typename Apply>
    static decltype(auto) with_midpoint(A const& a, B const& b, Apply const& use)
    {
        return midpoint_query<OperationTypes>::apply(a, b, use);
    }

    template <std::size_t Axis, typename Point>
    static std::pair<double, double> winding_bounds(Point const& point)
    {
        auto const estimate = operation_predicate_detail::coordinate_approximation<Axis>(point);
        return {estimate.lower_bound(), estimate.upper_bound()};
    }
};

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
