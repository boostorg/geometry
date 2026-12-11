// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_SEGMENT_INTERSECTION_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_SEGMENT_INTERSECTION_HPP

#include <array>
#include <cstddef>
#include <type_traits>

#include <boost/assert.hpp>

#include <boost/geometry/strategies/cartesian/exact/operation_geometry.hpp>
#include <boost/geometry/strategies/cartesian/exact/orientation.hpp>
#include <boost/geometry/strategies/cartesian/exact/segment.hpp>
#include <boost/geometry/strategies/detail/position_code.hpp>
#include <boost/geometry/views/detail/boundary_view.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

// An overlap keeps existing endpoints; at most one crossing needs new storage.
template <typename Types>
struct segment_intersection_result
{
    using point_type = point_ref<Types>;
    std::array<point_type, 2> intersections;
    std::size_t count = 0;
};

namespace implicit_segment_detail
{
template <typename Range>
Range const& source_range(Range const& range) { return range; }

template <typename Ring>
Ring const& source_range(geometry::detail::boundary_view<Ring> const& range)
{ return range.original_geometry(); }

template <typename Types, typename Range>
point_ref<Types> vertex(Range const& range, std::size_t index, std::false_type)
{
    return geometry_context<Types>::native_vertex(range, index);
}

template <typename Types, typename Range>
point_ref<Types> vertex(Range const& range, std::size_t index, std::true_type)
{
    return range[index];
}

template <typename Types, typename Range>
original_edge support(geometry_context<Types>& context, Range const& range,
                      std::size_t index, std::false_type)
{
    return {context.register_range(range), index};
}

template <typename Types, typename Range>
original_edge support(geometry_context<Types>&, Range const& range,
                      std::size_t index, std::true_type)
{
    auto const size = source_geometry_detail::range_size(range);
    auto const next = index + 1;
    bool const open_ring = std::is_same<geometry::tag_t<Range>, ring_tag>::value
                        && geometry::closure<Range>::value != closed;
    auto const result = range.incoming[open_ring ? next % size : next];
    BOOST_ASSERT(result.valid());
    return result;
}
} // namespace implicit_segment_detail

template <typename Types>
class implicit_segment_intersection
{
    using context_type = geometry_context<Types>;
    using point = point_ref<Types>;
    using coordinate = typename Types::coordinate_type;
    context_type& m_context;

    template <typename Edge>
    static point vertex(Edge const& edge, std::size_t offset)
    {
        auto const& range = implicit_segment_detail::source_range(edge.source);
        auto const index = source_geometry_detail::source_vertex_index(range, edge.index + offset,
                                                                       Edge::reversed);
        return implicit_segment_detail::vertex<Types>(range, index,
            has_supports<std::decay_t<decltype(range)>>{});
    }

    template <typename Edge>
    static original_edge support(context_type& context, Edge const& edge)
    {
        auto const& range = implicit_segment_detail::source_range(edge.source);
        auto const index = source_geometry_detail::source_edge_index(range, edge.index, Edge::reversed);
        return implicit_segment_detail::support(context, range, index,
            has_supports<std::decay_t<decltype(range)>>{});
    }

    template <typename A, typename B>
    struct construction
    {
        context_type& context;
        A const& first;
        B const& second;
        int endpoint_index;

        template <typename Segment1, typename Segment2>
        void calculate(point& output, Segment1 const&, Segment2 const&) const
        {
            switch (endpoint_index)
            {
            case 0: output = vertex(first, 0); return;
            case 1: output = vertex(first, 1); return;
            case 2: output = vertex(second, 0); return;
            case 3: output = vertex(second, 1); return;
            default:
                auto const a = support(context, first);
                auto const b = support(context, second);
                output = context.construct_intersection(a, b);
            }
        }
    };

public:
    explicit implicit_segment_intersection(context_type& context) : m_context(context) {}

    template <typename A, typename B, typename P>
    static int direction(A const& a, B const& b, P const& p)
    { return collinear_direction<void, Types>(a, b, p); }

    template <typename A, typename B>
    static bool same_turn_point(A const& a, B const& b)
    { return operation_equal<Types>(a, b); }

    template <typename A, typename B>
    static bool same_source_vertex(A const& a, B const& b)
    { return operation_equal<Types>(a, b); }

    template <typename P, typename Side>
    static int position(P const& a, P const& b, P const& p, Side const& side)
    {
        return get_position_code(a, b, p, side, &collinear_direction<void, Types, P, P, P>);
    }

    template <typename A, typename B, typename Policy>
    typename Policy::return_type contacts(A const& first, B const& second, Policy const&) const
    {
        BOOST_ASSERT(operation_equal<Types>(vertex(first, 0), first.at(0)));
        BOOST_ASSERT(operation_equal<Types>(vertex(first, 1), first.at(1)));
        BOOST_ASSERT(operation_equal<Types>(vertex(second, 0), second.at(0)));
        BOOST_ASSERT(operation_equal<Types>(vertex(second, 1), second.at(1)));
        using selected = segment_endpoint_policy<Policy, coordinate>;
        return cartesian_segment_events::classify<selected>(
            first.at(0), first.at(1), second.at(0), second.at(1),
            [](auto const& a, auto const& b, auto const& p) { return operation_orientation<Types>(a, b, p); },
            [](auto const& a, auto const& b) { return operation_equal<Types>(a, b); },
            [&](auto const&, auto const&)
            {
                auto const a0 = vertex(first, 0), a1 = vertex(first, 1);
                auto const b0 = vertex(second, 0), b1 = vertex(second, 1);
                return collinear_segment_event<selected, coordinate>(
                    model::referring_segment<point const>(a0, a1),
                    model::referring_segment<point const>(b0, b1));
            },
            [&](int endpoint_index)
            { return construction<A, B>{m_context, first, second, endpoint_index}; },
            [&](auto const&, int index) { return vertex(first, index); });
    }
};

}}}}}

#endif
