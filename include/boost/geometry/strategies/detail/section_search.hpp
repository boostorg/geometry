// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_SECTION_SEARCH_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_SECTION_SEARCH_HPP

#include <utility>

#include <boost/geometry/algorithms/assign.hpp>
#include <boost/geometry/algorithms/detail/disjoint/box_box.hpp>
#include <boost/geometry/algorithms/expand.hpp>
#include <boost/geometry/geometries/segment.hpp>
#include <boost/geometry/strategies/detail/section.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

enum class scan_order { decreasing = -1, constant = 0, increasing = 1, unprunable = 2 };

// The box type belongs to the selected dispatch, not to the umbrella as a
// whole. In particular buffer can use its generation strategy for the boxes.
template <typename Strategy, typename Box>
struct section_search
{
    using box_type = Box;
    Strategy const& strategy;

    template <typename Iterator>
    auto read(Iterator const& iterator) const
    {
        using point = typename section_iterator_point_type<Strategy, Iterator, Box>::type;
        point result;
        strategy.section().assign_point(strategy, iterator, result);
        return result;
    }

    template <typename P>
    bool duplicate(P const& a, P const& b) const
    { return strategy.section().duplicate(a, b); }

    template <std::size_t Axis, typename Edge>
    scan_order direction(Edge const& edge) const
    {
        int result;
        strategy.section().template directions<std::index_sequence<Axis>>(
            edge.subrange.at(0), edge.subrange.at(1), &result);
        return static_cast<scan_order>(result);
    }

    Box empty_box() const
    {
        Box box;
        geometry::assign_inverse(box);
        return box;
    }

    template <typename Edge>
    void expand(Box& box, Edge const& edge) const
    {
        using point = std::remove_reference_t<decltype(edge.subrange.at(0))>;
        model::referring_segment<point> const segment(edge.subrange.at(0), edge.subrange.at(1));
        geometry::expand(box, segment, strategy);
    }

    void merge(Box& box, Box const& other) const { geometry::expand(box, other, strategy); }

    bool may_overlap(Box const& box, Box const& other) const
    { return ! geometry::detail::disjoint::disjoint_box_box(box, other, strategy); }

    template <std::size_t Axis, typename Point>
    bool preceding(scan_order order, Point const& point, Box const& box, Box const& other) const
    {
        return order != scan_order::unprunable
            && strategy.section().template preceding<Axis>(static_cast<int>(order), point, box, other);
    }
};

}}}} // namespace boost::geometry::strategies::detail

#endif
