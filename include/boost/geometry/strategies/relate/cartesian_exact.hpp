// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_RELATE_CARTESIAN_EXACT_HPP
#define BOOST_GEOMETRY_STRATEGIES_RELATE_CARTESIAN_EXACT_HPP

#include <algorithm>
#include <iterator>
#include <type_traits>
#include <utility>

#include <boost/range/counting_range.hpp>
#include <boost/geometry/core/static_assert.hpp>
#include <boost/geometry/strategies/buffer/cartesian.hpp>
#include <boost/geometry/strategies/cartesian/exact/arithmetic.hpp>
#include <boost/geometry/strategies/cartesian/exact/box_primitives.hpp>
#include <boost/geometry/strategies/cartesian/exact/geometry_conversion.hpp>
#include <boost/geometry/strategies/cartesian/exact/implicit_box_clipping.hpp>
#include <boost/geometry/strategies/cartesian/exact/relate_primitives.hpp>
#include <boost/geometry/strategies/cartesian/exact/ring_topology_strategy.hpp>
#include <boost/geometry/strategies/cartesian/exact/segment.hpp>
#include <boost/geometry/strategies/cartesian/turn_in_ring_winding.hpp>
#include <boost/geometry/strategies/relate/cartesian.hpp>
#include <boost/geometry/strategies/relate/intersection_types.hpp>

namespace boost { namespace geometry { namespace strategies
{
namespace detail { namespace exact_cartesian
{
template <typename Types> class bound_strategy;

template <typename CoordinateType, typename A, typename B,
          bool = source_geometry_detail::native_sources<CoordinateType, A, B>::value>
struct bind_operation
{
    template <typename Apply>
    static void apply(Apply&&)
    {
        BOOST_GEOMETRY_STATIC_ASSERT_FALSE(
            "Exact Cartesian operations require supported, stable, losslessly promotable planar inputs.",
            CoordinateType, A, B);
    }
};

template <typename CoordinateType, typename A, typename B>
struct bind_operation<CoordinateType, A, B, true>
{
    template <typename Apply>
    static decltype(auto) apply(Apply&& run)
    {
        using types = operation_types<CoordinateType, A, B>;
        geometry_context<types> context;
        return std::forward<Apply>(run)(bound_strategy<types>(context));
    }
};
}}

namespace relate
{

namespace exact = strategies::detail::exact_cartesian;

/*!
\brief Exact topology for Cartesian straight-segment operations.
\tparam CoordinateType Common coordinate type to which all input coordinates convert
         losslessly: integral (up to 64 bits), float or double.
\details Intersections remain implicit until output. Constructed float and double
         coordinates are rounded to nearest in the output type, with ties to even.
         Integral output uses BG conversion.
         Rounding can collapse distinct exact vertices.
         Floating-point inputs denote their exact binary values.
         Supports relate and set operations on native points, segments,
         linestrings, rings, polygons, their corresponding multi-geometries,
         boxes and geometry collections where the algorithm supports the combination.
\note Requires finite two-dimensional inputs, round-to-nearest binary
      arithmetic and no floating-point overflow or underflow. Compiler
      options overriding the precise FP pragmas are not supported.
\note On MSVC, collection operations require standard-conforming mode (/permissive-).
*/
template <typename CoordinateType>
class cartesian_exact : public cartesian<CoordinateType>
{
    static_assert(exact::binary64_supported<CoordinateType>, "Exact Cartesian strategies require IEEE binary64 double");

public:
    template <typename Rings, typename Apply>
    void with_buffer_piece_strategy(Apply const& apply) const;

    template <typename Strategy, typename A, typename B, typename Apply>
    static decltype(auto) with_operands(Strategy const&, A const& a, B const& b, Apply&& run)
    {
        return exact::bind_operation<CoordinateType, A, B>::apply(
            [&](auto const& bound) -> decltype(auto)
            {
                return std::forward<Apply>(run)(a, b, bound);
            });
    }

    static auto points()
    { return exact::point_compare<CoordinateType, strategy::compare::less>{}; }

    static auto side() { return exact::side<CoordinateType>{}; }

    using equality_box_type = model::box<model::point<CoordinateType, 2, cs::cartesian>>;
    static constexpr unsigned all_equality_bounds = (1u << 4) - 1;

    template <typename Point>
    static int equality_bound_hits(Point const& point, equality_box_type const& bounds)
    {
        exact::check_coordinate_type<CoordinateType, Point>();
        CoordinateType const min_x = geometry::get<min_corner, 0>(bounds);
        CoordinateType const max_x = geometry::get<max_corner, 0>(bounds);
        CoordinateType const min_y = geometry::get<min_corner, 1>(bounds);
        CoordinateType const max_y = geometry::get<max_corner, 1>(bounds);
        CoordinateType const x = geometry::get<0>(point), y = geometry::get<1>(point);
        if (x < min_x || x > max_x || y < min_y || y > max_y) return -1;
        return int(x == min_x) | (int(x == max_x) << 1)
             | (int(y == min_y) << 2) | (int(y == max_y) << 3);
    }

    template <typename P, typename Q>
    static std::enable_if_t<exact::native_double_pair<P, Q>::value, bool>
    segment_overlap_has_length(P const& a, P const& b, Q const& c, Q const& d)
    {
        auto const x = exact::segment_extent_overlap<0>(a, b, c, d);
        auto const y = exact::segment_extent_overlap<1>(a, b, c, d);
        // Positive projected overlap also rules out a zero-length segment.
        return x >= 0 && y >= 0 && (x > 0 || y > 0)
            && side().apply(a, b, c) == 0 && side().apply(a, b, d) == 0;
    }

    static auto clustering() { return points(); }

    template <typename Compare, typename Equal>
    using compare_type = exact::point_compare<CoordinateType, Compare>;

    template <typename A, typename B>
    static auto relate(A const&, B const&, std::enable_if_t<
        util::is_pointlike<A>::value && util::is_pointlike<B>::value>* = nullptr)
    { return exact::point_equal<CoordinateType>{}; }

    template <typename A, typename B>
    static auto relate(A const&, B const&, std::enable_if_t<
        util::is_pointlike<A>::value && (util::is_linear<B>::value || util::is_polygonal<B>::value)>* = nullptr)
    { return exact::winding<CoordinateType>{}; }
};

} // namespace relate

namespace detail { namespace exact_cartesian
{

template <typename CoordinateType>
struct buffer_winding_predicates
{
    template <std::size_t D, typename A, typename B>
    static int compare(A const& a, B const& b)
    { return static_compare_coordinate<D, CoordinateType>(a, b); }

    template <typename P, typename S>
    static int side(P const& p, S const& a, S const& b)
    { return static_orientation<CoordinateType>(a, b, p); }

    template <typename P, typename S>
    static bool near_tip(P const& p, S const& a, S const& b, bool at_second)
    {
        return static_equal_points<CoordinateType>(p, at_second ? b : a);
    }
};

template <typename Types>
class bound_strategy : public relate::cartesian_exact<typename Types::coordinate_type>
{
    using coordinate = typename Types::coordinate_type;
    using context_type = geometry_context<Types>;
    using point = point_ref<Types>;
    context_type* m_context = nullptr;

public:
    bound_strategy() = default;
    explicit bound_strategy(context_type& context) : m_context(&context) {}

    using colocate_turns = std::false_type;
    using supports_direct_crossings = std::true_type;
    using segment_position_type = ratio_free_segment_order;
    template <typename P> using intersection_point_type = point;
    template <typename P> using intersection_result_type = segment_intersection_result<Types>;
    template <typename Iterator, typename Box>
    using section_point_type = typename section_search<coordinate>::template point_type<Iterator>;

    template <typename Strategy, typename A, typename B, typename Apply>
    static decltype(auto) with_operands(Strategy const& strategy, A const& a, B const& b, Apply&& run)
    { return std::forward<Apply>(run)(a, b, strategy); }

    auto segments() const { return implicit_segment_intersection<Types>(*m_context); }

    static auto segment_position() { return exact_cartesian::segment_position<coordinate>{}; }
    static auto ring_topology() { return exact_cartesian::ring_topology<Types>{}; }
    static auto section() { return section_search<coordinate>{}; }

    template <typename Point>
    static auto buffer_winding()
    {
        return strategy::buffer::turn_in_ring_winding<coordinate, buffer_winding_predicates<coordinate>>{};
    }

    static auto buffer_original_winding() { return exact_cartesian::winding<coordinate, 1>{}; }

    static auto buffer_section()
    {
        return exact_cartesian::enclosed_ring_section<decltype(buffer_original_winding())::scan_axis>{};
    }

    template <typename Point, typename Box>
    static bool buffer_turn_covered_by(Point const& point, search_box const& enclosure, Box const& box)
    {
        auto const& a = enclosure.min_corner();
        auto const& b = enclosure.max_corner();
        if (geometry::get<0>(b) < geometry::get<min_corner, 0>(box)
            || geometry::get<1>(b) < geometry::get<min_corner, 1>(box)
            || geometry::get<0>(a) > geometry::get<max_corner, 0>(box)
            || geometry::get<1>(a) > geometry::get<max_corner, 1>(box)) return false;
        if (geometry::get<0>(a) >= geometry::get<min_corner, 0>(box)
            && geometry::get<1>(a) >= geometry::get<min_corner, 1>(box)
            && geometry::get<0>(b) <= geometry::get<max_corner, 0>(box)
            && geometry::get<1>(b) <= geometry::get<max_corner, 1>(box)) return true;
        return point_in_box<false>::apply(point, box);
    }

    template <typename Box>
    static void expand_search_envelope(Box&) {}

    template <typename Box, typename Point>
    auto clip(Box const& box) const
    {
        return implicit_box_clipper<Types>(*m_context, box);
    }

    template <typename Box>
    auto box_boundary(Box const& box) const
    {
        typename working_geometry_models<Types>::template ring<true, true> ring;
        output().box_to_ring(box, ring);
        return ring;
    }

    static exact_box_intersection box_intersection() { return {}; }

    template <typename Geometry, typename Box>
    static auto envelope(Geometry const&, Box const&)
    { return search_box_envelope{}; }

    template <typename Box, typename Geometry>
    static auto expand(Box const&, Geometry const&)
    { return expand_search_box{}; }

    template <typename Point, typename Box>
    static auto covered_by(Point const&, Box const&, std::enable_if_t<util::is_pointlike<Point>::value>* = nullptr)
    { return point_in_box<false>{}; }

    template <typename A, typename B>
    static auto covered_by(A const&, B const&, std::enable_if_t<util::is_box<A>::value && util::is_box<B>::value>* = nullptr)
    { return box_in_box<false>{}; }

    template <typename Point, typename Box>
    static auto within(Point const&, Box const&, std::enable_if_t<util::is_pointlike<Point>::value>* = nullptr)
    { return point_in_box<true>{}; }

    template <typename A, typename B>
    static auto within(A const&, B const&, std::enable_if_t<util::is_box<A>::value && util::is_box<B>::value>* = nullptr)
    { return box_in_box<true>{}; }

    template <typename A, typename B>
    static auto disjoint(A const&, B const&, std::enable_if_t<util::is_box<A>::value && util::is_box<B>::value>* = nullptr)
    { return exact_box_disjoint{}; }

    template <typename Segment, typename Box>
    static auto disjoint(Segment const&, Box const&, std::enable_if_t<util::is_segment<Segment>::value && util::is_box<Box>::value>* = nullptr)
    { return exact_segment_box_disjoint{}; }

    auto output() const { return output_access<Types>(*m_context); }

    template <typename Range>
    static void reverse_output_range(Range& range)
    { reverse_supported<geometry::closure<Range>::value == closed>(range); }

    template <bool Reverse, typename Output, typename Source>
    void set_output_edge(Output& output, Source const& source, signed_size_type index) const
    {
        output.pending = index < 0 ? original_edge{} : edge_support(source, index, Reverse);
    }

    template <bool Reverse, typename Range>
    struct span_reader
    {
        bound_strategy const& strategy;
        Range const& source;
        decltype(boost::counting_range(signed_size_type{}, signed_size_type{})) vertices;

        point read(signed_size_type index) const
        {
            return implicit_segment_detail::vertex<Types>(source,
                source_geometry_detail::source_vertex_index(source, index, Reverse), has_supports<Range>{});
        }

        template <typename Output>
        void set_edge(Output& output, signed_size_type index) const
        {
            strategy.template set_output_edge<Reverse>(output, source, index);
        }
    };

    template <bool Reverse, bool Circular, typename Range>
    auto segment_span(Range const& range) const
    {
        auto const& source = implicit_segment_detail::source_range(range);
        signed_size_type const size = source_geometry_detail::range_size(source) + (Circular ? 1 : 0);
        return span_reader<Reverse, std::decay_t<decltype(source)>>{
            *this, source, boost::counting_range(signed_size_type(0), size)};
    }

private:
    template <typename Range>
    original_edge edge_support(Range const& range, std::size_t i, bool reverse) const
    {
        auto const& source = implicit_segment_detail::source_range(range);
        return implicit_segment_detail::support(*m_context, source,
            source_geometry_detail::source_edge_index(source, i, reverse),
            has_supports<std::decay_t<decltype(source)>>{});
    }
};

}} // namespace detail::exact_cartesian

namespace relate
{

namespace services
{

template <typename Types>
struct verify_turn_contacts<exact::bound_strategy<Types>> : std::false_type {};

template <typename Types, typename Collection>
struct overlay_output_type<exact::bound_strategy<Types>, Collection>
{
    using type = typename exact::output_access<Types>::template working_type<Collection>;
};

template <typename Types, typename Point>
struct box_type<exact::bound_strategy<Types>, Point>
{
    using type = exact::search_box;
};

} // namespace services

template <typename CoordinateType>
template <typename Rings, typename Apply>
void cartesian_exact<CoordinateType>::with_buffer_piece_strategy(Apply const& apply) const
{
    using C = geometry::coordinate_type_t<Rings>;
    static_assert(std::is_floating_point<C>::value,
                  "Exact Cartesian buffer requires floating-point offset vertices");
    exact::bind_operation<CoordinateType, Rings, Rings>::apply(
        [&](auto const& bound) { apply(bound, strategies::buffer::cartesian<>{}); });
}

} // namespace relate

}}} // namespace boost::geometry::strategies

#endif
