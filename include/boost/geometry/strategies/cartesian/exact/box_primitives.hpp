// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_BOX_PRIMITIVES_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_BOX_PRIMITIVES_HPP

#include <cstddef>
#include <type_traits>

#include <boost/geometry/algorithms/assign.hpp>
#include <boost/geometry/algorithms/for_each.hpp>
#include <boost/geometry/geometries/box.hpp>
#include <boost/geometry/geometries/point.hpp>
#include <boost/geometry/strategy/cartesian/envelope_boxes.hpp>
#include <boost/geometry/strategy/cartesian/expand_box.hpp>
#include <boost/geometry/strategies/cartesian/exact/coordinate_comparison.hpp>
#include <boost/geometry/strategies/cartesian/exact/orientation.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_operands.hpp>
#include <boost/geometry/views/detail/indexed_point_view.hpp>
namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

using search_point = model::point<double, 2, cs::cartesian>;
using search_box = model::box<search_point>;

namespace exact_box_detail
{
template <typename Box>
bool ordered(Box const& box)
{
    return geometry::get<min_corner, 0>(box) <= geometry::get<max_corner, 0>(box)
        && geometry::get<min_corner, 1>(box) <= geometry::get<max_corner, 1>(box);
}
} // namespace exact_box_detail

struct expand_search_box
{
    static void apply(search_box& box, search_box const& other)
    {
        // Stock Cartesian expansion treats the corners as points.
        if (exact_box_detail::ordered(other))
            strategy::expand::cartesian_box::apply(box, other);
    }

    template <typename Geometry>
    static void apply(search_box& box, Geometry const& geometry)
    {
        add(box, geometry, geometry::tag_t<Geometry>{});
    }

private:
    template <typename Point>
    static void add(search_box& box, Point const& point, point_tag)
    {
        using operation_predicate_detail::coordinate_approximation;
        auto const x = coordinate_approximation<0>(point);
        auto const y = coordinate_approximation<1>(point);
        strategy::expand::cartesian_box::apply(box,
            search_box(search_point(x.lower_bound(), y.lower_bound()),
                       search_point(x.upper_bound(), y.upper_bound())));
    }

    template <typename Segment>
    static void add(search_box& box, Segment const& segment, segment_tag)
    {
        apply(box, geometry::detail::indexed_point_view<Segment const, 0>(segment));
        apply(box, geometry::detail::indexed_point_view<Segment const, 1>(segment));
    }

    template <typename Box>
    static void add(search_box& box, Box const& other, box_tag)
    {
        if (exact_box_detail::ordered(other))
        {
            apply(box, geometry::detail::indexed_point_view<Box const, min_corner>(other));
            apply(box, geometry::detail::indexed_point_view<Box const, max_corner>(other));
        }
    }

    template <typename Geometry, typename Tag>
    static void add(search_box& box, Geometry const& geometry, Tag)
    {
        geometry::for_each_point(geometry, [&](auto const& p) { apply(box, p); });
    }
};

struct search_box_envelope : strategy::envelope::cartesian_boxes
{
    template <typename Box>
    static void apply(state<Box>& state, Box const& box)
    {
        if (exact_box_detail::ordered(box))
            strategy::envelope::cartesian_boxes::apply(state, box);
    }

    template <typename A, typename B>
    static void apply(A const& a, B const& b, search_box& box)
    {
        apply(a, box);
        expand_search_box::apply(box, b);
    }

    template <typename Geometry, std::enable_if_t<!std::is_void<geometry::tag_t<Geometry>>::value, int> = 0>
    static void apply(Geometry const& geometry, search_box& box)
    {
        geometry::assign_inverse(box);
        expand_search_box::apply(box, geometry);
    }
};

template <bool Strict>
struct point_in_box
{
    template <std::size_t D, typename Point, typename Box>
    static bool within(Point const& point, Box const& box)
    {
        auto const low = geometry::detail::indexed_point_view<Box const, min_corner>(box);
        auto const high = geometry::detail::indexed_point_view<Box const, max_corner>(box);
        int const left = static_compare_coordinate<D>(low, point);
        int const right = static_compare_coordinate<D>(point, high);
        return Strict ? left < 0 && right < 0 : left <= 0 && right <= 0;
    }

    template <typename Point, typename Box>
    static bool apply(Point const& point, Box const& box)
    {
        return within<0>(point, box) && within<1>(point, box);
    }
};

namespace exact_box_detail
{
template <std::size_t D, std::size_t I, std::size_t J, typename A, typename B>
int compare(A const& a, B const& b)
{
    return static_compare_coordinate<D>(geometry::detail::indexed_point_view<A const, I>(a),
                                        geometry::detail::indexed_point_view<B const, J>(b));
}

template <std::size_t D, typename A, typename B>
bool separated(A const& a, B const& b)
{
    return compare<D, max_corner, min_corner>(a, b) < 0
        || compare<D, max_corner, min_corner>(b, a) < 0
        || compare<D, max_corner, min_corner>(a, a) < 0
        || compare<D, max_corner, min_corner>(b, b) < 0;
}

template <std::size_t D, std::size_t I, typename In, typename Out>
void copy_bound(In const& in, Out& out)
{
    using coordinate = geometry::coordinate_type_t<Out>;
    geometry::set<I, D>(out, geometry::util::numeric_cast<coordinate>(geometry::get<I, D>(in)));
}
} // namespace exact_box_detail

struct exact_box_intersection
{
    template <std::size_t D, typename A, typename B, typename Out>
    static bool apply_dimension(A const& a, B const& b, Out& out)
    {
        using namespace exact_box_detail;
        bool const upper_from_b = compare<D, max_corner, max_corner>(a, b) > 0;
        auto const intersect = [&](auto const& lower, auto const& upper)
        {
            // An empty interval also covers the case of an inverse input box.
            if (compare<D, min_corner, max_corner>(lower, upper) > 0) return false;
            copy_bound<D, min_corner>(lower, out);
            copy_bound<D, max_corner>(upper, out);
            return true;
        };
        auto const with_lower = [&](auto const& lower)
        {
            return upper_from_b ? intersect(lower, b) : intersect(lower, a);
        };
        return compare<D, min_corner, min_corner>(a, b) < 0 ? with_lower(b) : with_lower(a);
    }

    template <typename A, typename B, typename Out>
    static bool apply(A const& a, B const& b, Out& out)
    {
        return apply_dimension<0>(a, b, out) && apply_dimension<1>(a, b, out);
    }
};

struct exact_box_disjoint
{
    template <typename A, typename B>
    static bool apply(A const& a, B const& b)
    {
        return exact_box_detail::separated<0>(a, b) || exact_box_detail::separated<1>(a, b);
    }
};

template <bool Strict>
struct box_in_box
{
    template <std::size_t D, typename A, typename B>
    static bool contains(A const& a, B const& b)
    {
        using namespace exact_box_detail;
        return compare<D, min_corner, min_corner>(a, b) >= 0
            && compare<D, max_corner, max_corner>(a, b) <= 0
            && compare<D, min_corner, max_corner>(a, a) <= (Strict ? -1 : 0);
    }

    template <typename A, typename B>
    static bool apply(A const& a, B const& b)
    {
        return contains<0>(a, b) && contains<1>(a, b);
    }
};

struct exact_segment_box_disjoint
{
    template <std::size_t D, typename A, typename B, typename Box>
    static bool separated(A const& a, B const& b, Box const& box)
    {
        using geometry::detail::indexed_point_view;
        indexed_point_view<Box const, min_corner> const low(box);
        indexed_point_view<Box const, max_corner> const high(box);
        return (static_compare_coordinate<D>(a, low) < 0 && static_compare_coordinate<D>(b, low) < 0)
            || (static_compare_coordinate<D>(a, high) > 0 && static_compare_coordinate<D>(b, high) > 0)
            || static_compare_coordinate<D>(low, high) > 0;
    }

    template <typename Segment, typename Box>
    static bool apply(Segment const& segment, Box const& box)
    {
        using geometry::detail::indexed_point_view;
        indexed_point_view<Segment const, 0> const a(segment);
        indexed_point_view<Segment const, 1> const b(segment);
        if (separated<0>(a, b, box) || separated<1>(a, b, box)) return true;

        // The remaining separating axis is normal to the segment.
        using vertex = source_geometry_detail::indexed_access<Box>;
        int const side = static_orientation(a, b, vertex{box, 0});
        return side != 0 && static_orientation(a, b, vertex{box, 1}) == side
            && static_orientation(a, b, vertex{box, 2}) == side
            && static_orientation(a, b, vertex{box, 3}) == side;
    }
};

}}}}}

#endif
