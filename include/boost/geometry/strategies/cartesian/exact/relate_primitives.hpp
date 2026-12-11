// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Licensed under the Boost Software License, Version 1.0.
// http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_RELATE_PRIMITIVES_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_RELATE_PRIMITIVES_HPP

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <type_traits>
#include <utility>
#include <boost/geometry/core/access.hpp>
#include <boost/geometry/core/coordinate_type.hpp>
#include <boost/geometry/geometries/point.hpp>
#include <boost/geometry/policies/relate/intersection_points.hpp>
#include <boost/geometry/policies/relate/intersection_policy.hpp>
#include <boost/geometry/views/detail/iterator_point_view.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_dispatch.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_operands.hpp>
#include <boost/geometry/strategies/cartesian/exact/native_traits.hpp>
#include <boost/geometry/strategies/cartesian/exact/orientation.hpp>
#include <boost/geometry/strategies/compare.hpp>
#include <boost/geometry/strategies/detail/section.hpp>
#include <boost/geometry/util/sequence.hpp>
#include <boost/geometry/views/detail/indexed_point_view.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

template <typename CoordinateType>
struct side
{
    using cs_tag = cartesian_tag;

    template <typename A, typename B, typename P>
    static int apply(A const& a, B const& b, P const& p)
    {
        check_coordinate_type<CoordinateType, A>();
        check_coordinate_type<CoordinateType, B>();
        check_coordinate_type<CoordinateType, P>();
        return static_orientation<CoordinateType>(a, b, p);
    }

    template <typename A, typename B, typename P>
    static int direction_code(A const& first, B const& second, P const& point)
    {
        return collinear_direction<CoordinateType>(first, second, point);
    }
};

template <typename CoordinateType>
struct point_equal
{
    using cs_tag = cartesian_tag;

    template <typename A, typename B>
    static bool apply(A const& a, B const& b)
    {
        check_coordinate_type<CoordinateType, A>();
        check_coordinate_type<CoordinateType, B>();
        return static_equal_points<CoordinateType>(a, b);
    }
};

template <std::size_t Axis>
struct enclosed_ring_section
{
    static constexpr std::size_t scan_axis = Axis;

    template <typename Enclosure>
    static Enclosure const& prepare(Enclosure const& enclosure) { return enclosure; }

    template <typename Section, typename Enclosure>
    static bool overlaps(Section const& section, Enclosure const& enclosure)
    {
        auto const& box = section.bounding_box;
        return geometry::get<max_corner, Axis>(enclosure) >= geometry::get<min_corner, Axis>(box)
            && geometry::get<min_corner, Axis>(enclosure) <= geometry::get<max_corner, Axis>(box);
    }

    template <typename Vertex, typename Enclosure>
    static bool past_query(int, Vertex const&, Enclosure const&) { return false; }
};

template <typename P, typename Q>
using native_double_pair = std::integral_constant<bool,
    !operation_predicate_detail::has_operation_types<P>::value
    && !operation_predicate_detail::has_operation_types<Q>::value
    && std::is_same<coordinate_type_t<P>, double>::value
    && std::is_same<coordinate_type_t<Q>, double>::value>;

template <std::size_t D, typename P, typename Q>
int segment_extent_overlap(P const& a, P const& b, Q const& c, Q const& d)
{
    auto const first = std::minmax({geometry::get<D>(a), geometry::get<D>(b)});
    auto const second = std::minmax({geometry::get<D>(c), geometry::get<D>(d)});
    auto const lo = (std::max)(first.first, second.first);
    auto const hi = (std::min)(first.second, second.second);
    return hi < lo ? -1 : hi > lo ? 1 : 0;
}

template <typename CoordinateType, std::size_t Axis = 1>
struct winding
{
    static_assert(Axis < 2, "Cartesian winding requires a planar scan axis");
    using cs_tag = cartesian_tag;
    struct state_type { int count = 0; bool boundary = false; };

    static constexpr std::size_t scan_axis = Axis;

    template <typename P, typename FirstPoint, typename SecondPoint = FirstPoint>
    static bool apply(P const& point, FirstPoint const& first, SecondPoint const& second,
                      state_type& state)
    {
        check_coordinate_type<CoordinateType, P>();
        check_coordinate_type<CoordinateType, FirstPoint>();
        check_coordinate_type<CoordinateType, SecondPoint>();
        int const a = static_compare_coordinate<Axis, CoordinateType>(first, point);
        int const b = static_compare_coordinate<Axis, CoordinateType>(second, point);
        // Only a segment meeting the scan line can contain the point or
        // cross its ray. A segment on that line only needs the other axis.
        if (a * b > 0) { return true; }
        if (a == 0 && b == 0)
        {
            if (static_compare_coordinate<1 - Axis, CoordinateType>(first, point)
                * static_compare_coordinate<1 - Axis, CoordinateType>(second, point) <= 0)
            {
                state.boundary = true;
                return false;
            }
            return true;
        }
        int const side = (Axis == 1 ? 1 : -1) * static_orientation<CoordinateType>(first, second, point);
        if (side == 0 && static_compare_coordinate<1 - Axis, CoordinateType>(first, point)
                * static_compare_coordinate<1 - Axis, CoordinateType>(second, point) <= 0)
        {
            state.boundary = true;
            return false;
        }
        if (a <= 0 && b > 0 && side > 0)
        {
            ++state.count;
        }
        else if (b <= 0 && a > 0 && side < 0)
        {
            --state.count;
        }
        return true;
    }

    static int result(state_type const& state)
    {
        return state.boundary ? 0 : state.count == 0 ? -1 : 1;
    }
};

template <typename CoordinateType, typename ComparePolicy>
struct point_compare
{
    template <typename A, typename B>
    static bool equals(A const& a, B const& b) { return point_equal<CoordinateType>::apply(a, b); }

    template <std::size_t Dimension, typename A, typename B>
    static int compare(A const& first, B const& second)
    {
        check_coordinate_type<CoordinateType, A>();
        check_coordinate_type<CoordinateType, B>();
        return static_compare_coordinate<Dimension, CoordinateType>(first, second);
    }

    template <typename A, typename B>
    static int compare(A const& first, B const& second)
    {
        check_coordinate_type<CoordinateType, A>();
        check_coordinate_type<CoordinateType, B>();
        return static_compare_points<CoordinateType>(first, second);
    }

    template <typename A, typename B>
    static bool apply(A const& first, B const& second)
    {
        int const order = compare(first, second);
        return std::is_same<ComparePolicy, strategy::compare::equal_to>::value
            ? order == 0 : ComparePolicy::apply(order, 0);
    }
};

template <typename CoordinateType>
struct section_search
{
    template <typename Iterator>
    using input_point = typename std::iterator_traits<Iterator>::value_type;

    template <typename Iterator>
    using point_type = std::conditional_t<
        std::is_default_constructible<input_point<Iterator>>::value
            && std::is_assignable<input_point<Iterator>&, decltype(*std::declval<Iterator&>())>::value,
        input_point<Iterator>, model::point<coordinate_type_t<input_point<Iterator>>, 2, cs::cartesian>>;

    template <std::size_t Dimension, typename P, typename Q>
    static bool segments_disjoint(P const& a, P const& b, Q const& c, Q const& d)
    {
        return segments_disjoint<Dimension>(a, b, c, d, native_double_pair<P, Q>{});
    }

    template <typename Strategy, typename Iterator, typename Point>
    static void assign_point(Strategy const&, Iterator iterator, Point& point)
    {
        assign_point(point, *iterator, std::is_same<Point, input_point<Iterator>>{});
    }

    template <typename Dimensions, typename Point, std::size_t... I>
    static void directions(Point const& previous, Point const& current, int* result,
                           std::index_sequence<I...>)
    {
        int const unused[] = {0, (result[I] = static_compare_coordinate<
            util::sequence_element<I, Dimensions>::type::value, CoordinateType>(current, previous), 0)...};
        (void)unused;
    }

    template <typename Dimensions, typename Point>
    static void directions(Point const& previous, Point const& current, int* result)
    {
        directions<Dimensions>(previous, current, result,
            std::make_index_sequence<util::sequence_size<Dimensions>::value>{});
    }

    template <typename Point>
    static bool duplicate(Point const& a, Point const& b)
    {
        return static_equal_points<CoordinateType>(a, b);
    }

    template <typename Box>
    static void expand_box(Box&) {}

    template <std::size_t D, typename Point, typename Box>
    static bool preceding(int direction, Point const& point, Box const&, Box const& other)
    {
        if (direction == 0) return false;
        // Search bounds have their own format. Never promote an enclosure
        // endpoint to the geometry's coordinate type (e.g. to int64_t).
        auto const position = operation_predicate_detail::coordinate_approximation<D>(point);
        return direction > 0
            ? position.upper_bound() < geometry::get<min_corner, D>(other)
            : position.lower_bound() > geometry::get<max_corner, D>(other);
    }

private:
    template <typename Point, typename Input>
    static void assign_point(Point& point, Input&& input, std::true_type)
    {
        point = std::forward<Input>(input);
    }

    template <typename Point, typename Input>
    static void assign_point(Point& point, Input const& input, std::false_type)
    {
        geometry::set<0>(point, geometry::get<0>(input));
        geometry::set<1>(point, geometry::get<1>(input));
    }

    template <std::size_t D, typename P, typename Q>
    static bool segments_disjoint(P const& a, P const& b, Q const& c, Q const& d, std::true_type)
    {
        return segment_extent_overlap<D>(a, b, c, d) < 0;
    }

    template <std::size_t D, typename P, typename Q>
    static bool segments_disjoint(P const&, P const&, Q const&, Q const&, std::false_type) { return false; }
};

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
