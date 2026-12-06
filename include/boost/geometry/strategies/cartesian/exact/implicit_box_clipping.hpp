// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_BOX_CLIPPING_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_BOX_CLIPPING_HPP

#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>
#include <boost/assert.hpp>
#include <boost/geometry/geometries/segment.hpp>
#include <boost/geometry/strategies/cartesian/exact/coordinate_comparison.hpp>
#include <boost/geometry/strategies/cartesian/exact/implicit_segment_intersection.hpp>
#include <boost/geometry/strategies/cartesian/exact/orientation.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

template <typename OperationTypes>
class implicit_box_clipper
{
public:
    using point_type = point_ref<OperationTypes>;

private:
    geometry_context<OperationTypes>& m_context;
    std::size_t m_box_range;
    point_type m_lower, m_upper;

    point_type cross(original_edge input, point_type const& bound, std::size_t face, bool degenerate) const
    {
        // A zero-length face contributes its original corner, not a line.
        if (degenerate) return bound;
        return m_context.construct_intersection(input, {m_box_range, face});
    }

    template <std::size_t Dimension, int Direction, std::size_t Face>
    bool clip_halfplane(original_edge input, point_type const& bound,
                        point_type& a, point_type& b, bool& clipped_a, bool& clipped_b) const
    {
        int const ca = Direction * operation_compare_coordinate<Dimension, OperationTypes>(a, bound);
        int const cb = Direction * operation_compare_coordinate<Dimension, OperationTypes>(b, bound);
        if (ca < 0 && cb < 0) return false;
        if (ca >= 0 && cb >= 0) return true;
        if (ca == 0) { b = a; clipped_b = true; return true; }
        if (cb == 0) { a = b; clipped_a = true; return true; }
        bool const degenerate = operation_compare_coordinate<1 - Dimension, OperationTypes>(m_lower, m_upper) == 0;
        if (ca < 0) { a = cross(input, bound, Face, degenerate); clipped_a = true; }
        else { b = cross(input, bound, Face, degenerate); clipped_b = true; }
        return true;
    }

    bool clip_point_box(model::referring_segment<point_type>& segment,
                        bool& first_clipped, bool& second_clipped) const
    {
        if (operation_orientation<OperationTypes>(segment.first, segment.second, m_lower) != 0
            || operation_compare_coordinate<0, OperationTypes>(segment.first, m_lower)
                * operation_compare_coordinate<0, OperationTypes>(segment.second, m_lower) > 0
            || operation_compare_coordinate<1, OperationTypes>(segment.first, m_lower)
                * operation_compare_coordinate<1, OperationTypes>(segment.second, m_lower) > 0)
        {
            return false;
        }
        first_clipped = !operation_equal<OperationTypes>(segment.first, m_lower);
        second_clipped = !operation_equal<OperationTypes>(segment.second, m_lower);
        if (first_clipped) segment.first = m_lower;
        if (second_clipped) segment.second = m_lower;
        return true;
    }

public:
    template <typename Box>
    implicit_box_clipper(geometry_context<OperationTypes>& context, Box const& box)
        : m_context(context), m_box_range(context.register_range(box))
        , m_lower(context.native_vertex(box, 0)), m_upper(context.native_vertex(box, 2))
    {
        static_assert(std::is_same<geometry::tag_t<Box>, box_tag>::value
            && native_coordinate_supported<geometry::coordinate_type_t<Box>>::value,
            "Implicit box clipping requires the original native box");
    }

    struct equals_point_point_strategy_type
    {
        using cs_tag = cartesian_tag;
        template <typename A, typename B>
        static bool apply(A const& a, B const& b) { return operation_equal<OperationTypes>(a, b); }

    };

    static equals_point_point_strategy_type get_equals_point_point_strategy() { return {}; }

    struct segment_result
    {
        bool visible;
        original_edge input;

        explicit operator bool() const { return visible; }

        template <typename Range>
        void set_output_edge(Range& out) const { out.pending = input; }
    };

    template <typename Source, typename Vertex>
    segment_result clip_segment(Source const& source, std::size_t index, Vertex const&, Vertex const&,
                                point_type& first, point_type& second,
                                bool& first_clipped, bool& second_clipped) const
    {
        using supports = has_supports<Source>;
        auto const input = implicit_segment_detail::support(m_context, source, index, supports{});
        BOOST_ASSERT(input.valid());
        first = implicit_segment_detail::vertex<OperationTypes>(source, index, supports{});
        second = implicit_segment_detail::vertex<OperationTypes>(source, index + 1, supports{});
        int const width = operation_compare_coordinate<0, OperationTypes>(m_upper, m_lower);
        int const height = operation_compare_coordinate<1, OperationTypes>(m_upper, m_lower);
        if (width < 0 || height < 0) return {false, input};
        if (width == 0 && height == 0)
        {
            model::referring_segment<point_type> segment(first, second);
            return {clip_point_box(segment, first_clipped, second_clipped), input};
        }

        auto a = first, b = second;
        bool clipped_a = false, clipped_b = false;
        bool visible;
        if (height == 0)
        {
            // Collapse onto the nondegenerate original horizontal faces before
            // testing the zero-length vertical faces.
            visible = clip_halfplane<1, 1, 3>(input, m_lower, a, b, clipped_a, clipped_b)
                && clip_halfplane<1, -1, 1>(input, m_upper, a, b, clipped_a, clipped_b)
                && clip_halfplane<0, 1, 0>(input, m_lower, a, b, clipped_a, clipped_b)
                && clip_halfplane<0, -1, 2>(input, m_upper, a, b, clipped_a, clipped_b);
        }
        else
        {
            visible = clip_halfplane<0, 1, 0>(input, m_lower, a, b, clipped_a, clipped_b)
                && clip_halfplane<0, -1, 2>(input, m_upper, a, b, clipped_a, clipped_b)
                && clip_halfplane<1, 1, 3>(input, m_lower, a, b, clipped_a, clipped_b)
                && clip_halfplane<1, -1, 1>(input, m_upper, a, b, clipped_a, clipped_b);
        }
        if (!visible) return {false, input};
        first_clipped = clipped_a;
        second_clipped = clipped_b;
        if (clipped_a) first = std::move(a);
        if (clipped_b) second = std::move(b);
        return {true, input};
    }
};

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif // BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_BOX_CLIPPING_HPP
