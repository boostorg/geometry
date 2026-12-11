// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2007-2014 Barend Gehrels, Amsterdam, the Netherlands.
// Copyright (c) 2023 Adam Wulkiewicz, Lodz, Poland.

// This file was modified by Oracle on 2014-2024.
// Modifications copyright (c) 2014-2024 Oracle and/or its affiliates.
// Contributed and/or modified by Vissarion Fysikopoulos, on behalf of Oracle
// Contributed and/or modified by Menelaos Karavelas, on behalf of Oracle
// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_COPY_SEGMENTS_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_COPY_SEGMENTS_HPP


#include <array>
#include <algorithm>
#include <type_traits>
#include <vector>

#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>
#include <boost/range/size.hpp>

#include <boost/geometry/algorithms/detail/assign_box_corners.hpp>
#include <boost/geometry/algorithms/detail/signed_size_type.hpp>
#include <boost/geometry/algorithms/detail/overlay/append_no_duplicates.hpp>
#include <boost/geometry/algorithms/detail/overlay/append_no_dups_or_spikes.hpp>
#include <boost/geometry/views/detail/polygon_ring.hpp>
#include <boost/geometry/algorithms/not_implemented.hpp>

#include <boost/geometry/core/assert.hpp>
#include <boost/geometry/core/ring_type.hpp>
#include <boost/geometry/core/tags.hpp>

#include <boost/geometry/geometries/concepts/check.hpp>

#include <boost/geometry/iterators/ever_circling_iterator.hpp>

#include <boost/geometry/util/range.hpp>

#include <boost/geometry/views/detail/closed_clockwise_view.hpp>


namespace boost { namespace geometry
{


#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace copy_segments
{

template <typename Range, typename Point, typename Strategy>
inline void append_vertex(Range& output, Point const& point, Strategy const& strategy, std::true_type)
{
    detail::overlay::append_no_dups_or_spikes(output, point, strategy);
}

template <typename Range, typename Point, typename Strategy>
inline void append_vertex(Range& output, Point const& point, Strategy const& strategy, std::false_type)
{
    detail::overlay::append_no_duplicates(output, point, strategy);
}

template <typename Range>
struct ordinary_span
{
    Range vertices;

    template <typename Point>
    static Point const& read(Point const& point) { return point; }

    template <typename Output>
    static void set_edge(Output&, signed_size_type) {}
};

template <bool Reverse, bool Circular, typename Source, typename Strategy, typename MakeView>
auto make_span(Source const& source, Strategy const& strategy, MakeView const&, int)
    -> decltype(strategy.template segment_span<Reverse, Circular>(source))
{
    return strategy.template segment_span<Reverse, Circular>(source);
}

template <bool Reverse, bool Circular, typename Source, typename Strategy, typename MakeView>
auto make_span(Source const& source, Strategy const&, MakeView const& make_view, ...)
{
    return ordinary_span<decltype(make_view(source))>{make_view(source)};
}

template <typename Iterator>
Iterator span_iterator(Iterator begin, Iterator, signed_size_type first, std::false_type)
{
    return begin + first;
}

template <typename Iterator>
auto span_iterator(Iterator begin, Iterator end, signed_size_type first, std::true_type)
{
    return geometry::ever_circling_iterator<Iterator>(begin, end, begin + first);
}

template <bool Reverse, bool Circular, bool RemoveSpikes, typename Source, typename SegmentIdentifier,
          typename Strategy, typename RangeOut, typename MakeView>
inline void copy_span(Source const& source, SegmentIdentifier const& seg_id, signed_size_type to_index,
                      Strategy const& strategy, RangeOut& output, MakeView const& make_view)
{
    auto const span = make_span<Reverse, Circular>(source, strategy, make_view, 0);
    signed_size_type const size = boost::size(span.vertices);
    auto const first = seg_id.segment_index + 1;
    // The first copied vertex arrives on the turn's edge. After the last
    // vertex, the next turn arrives on that vertex's outgoing edge.
    span.set_edge(output, seg_id.segment_index);
    if (!Circular && (first < 0 || first > to_index || to_index >= size)) return;
    BOOST_GEOMETRY_ASSERT(first >= 0 && first < size && to_index >= 0 && to_index < size);
    auto const count = (first <= to_index ? 0 : size) + to_index - first + 1;
    auto const edge_count = size - 1;
    auto it = span_iterator(boost::begin(span.vertices), boost::end(span.vertices),
                            first, std::integral_constant<bool, Circular>{});
    auto index = first;
    for (signed_size_type i = 0; i < count; ++i, ++it)
    {
        if (edge_count > 0 && (Circular || index > 0))
            span.set_edge(output, index == 0 ? edge_count - 1 : index - 1);
        append_vertex(output, span.read(*it), strategy, std::integral_constant<bool, RemoveSpikes>{});
        if (++index == size && Circular) index = 0;
    }
    if (edge_count > 0)
        span.set_edge(output, Circular && to_index == edge_count ? 0 : (std::min)(to_index, edge_count - 1));
}

template <bool Reverse>
struct copy_segments_ring
{
    template
    <
        typename Ring,
        typename SegmentIdentifier,
        typename Strategy,
        typename RangeOut
    >
    static inline void apply(Ring const& ring,
            SegmentIdentifier const& seg_id,
            signed_size_type to_index,
            Strategy const& strategy,
            RangeOut& current_output)
    {
        copy_span<Reverse, true, true>(ring, seg_id, to_index, strategy, current_output, [](Ring const& source)
        {
            return detail::closed_clockwise_view<Ring const, closure<Ring>::value,
                                                Reverse ? counterclockwise : clockwise>(source);
        });
    }
};

template <bool Reverse, bool RemoveSpikes = true>
struct copy_segments_linestring
{
    template
    <
        typename LineString,
        typename SegmentIdentifier,
        typename SideStrategy,
        typename RangeOut
    >
    static inline void apply(LineString const& ls,
            SegmentIdentifier const& seg_id,
            signed_size_type to_index,
            SideStrategy const& strategy,
            RangeOut& current_output)
    {
        copy_span<Reverse, false, RemoveSpikes>(ls, seg_id, to_index, strategy, current_output,
            [](LineString const& source) -> LineString const& { return source; });
    }
};

template <bool Reverse>
struct copy_segments_polygon
{
    template
    <
        typename Polygon,
        typename SegmentIdentifier,
        typename SideStrategy,
        typename RangeOut
    >
    static inline void apply(Polygon const& polygon,
            SegmentIdentifier const& seg_id,
            signed_size_type to_index,
            SideStrategy const& strategy,
            RangeOut& current_output)
    {
        detail::visit_polygon_ring(polygon, seg_id.ring_index, [&](auto const& ring)
        {
            copy_segments_ring<Reverse>::apply(ring, seg_id, to_index, strategy, current_output);
        });
    }
};


template <bool Reverse>
struct copy_segments_box
{
    template
    <
        typename Box,
        typename SegmentIdentifier,
        typename SideStrategy,
        typename RangeOut
    >
    static inline void apply(Box const& box,
            SegmentIdentifier const& seg_id,
            signed_size_type to_index,
            SideStrategy const& strategy,
            RangeOut& current_output)
    {
        copy_span<Reverse, true, true>(box, seg_id, to_index, strategy, current_output, [](Box const& source)
        {
            std::array<point_type_t<Box>, 5> corners;
            assign_box_corners_oriented<Reverse>(source, corners);
            corners[4] = corners[0];
            return corners;
        });
    }
};


template<typename Policy>
struct copy_segments_multi
{
    template
    <
        typename MultiGeometry,
        typename SegmentIdentifier,
        typename SideStrategy,
        typename RangeOut
    >
    static inline void apply(MultiGeometry const& multi_geometry,
            SegmentIdentifier const& seg_id,
            signed_size_type to_index,
            SideStrategy const& strategy,
            RangeOut& current_output)
    {

        BOOST_GEOMETRY_ASSERT
            (
                seg_id.multi_index >= 0
                && static_cast<std::size_t>(seg_id.multi_index) < boost::size(multi_geometry)
            );

        // Call the single-version
        Policy::apply(range::at(multi_geometry, seg_id.multi_index),
                      seg_id, to_index,
                      strategy,
                      current_output);
    }
};


}} // namespace detail::copy_segments
#endif // DOXYGEN_NO_DETAIL


#ifndef DOXYGEN_NO_DISPATCH
namespace dispatch
{

template
<
    typename Tag,
    bool Reverse
>
struct copy_segments : not_implemented<Tag>
{};


template <bool Reverse>
struct copy_segments<ring_tag, Reverse>
    : detail::copy_segments::copy_segments_ring<Reverse>
{};


template <bool Reverse>
struct copy_segments<linestring_tag, Reverse>
    : detail::copy_segments::copy_segments_linestring<Reverse>
{};

template <bool Reverse>
struct copy_segments<polygon_tag, Reverse>
    : detail::copy_segments::copy_segments_polygon<Reverse>
{};


template <bool Reverse>
struct copy_segments<box_tag, Reverse>
    : detail::copy_segments::copy_segments_box<Reverse>
{};


template<bool Reverse>
struct copy_segments<multi_polygon_tag, Reverse>
    : detail::copy_segments::copy_segments_multi
        <
            detail::copy_segments::copy_segments_polygon<Reverse>
        >
{};


} // namespace dispatch
#endif // DOXYGEN_NO_DISPATCH


/*!
    \brief Copy segments from a geometry, starting with the specified segment (seg_id)
        until the specified index (to_index)
    \ingroup overlay
 */
template
<
    bool Reverse,
    typename Geometry,
    typename SegmentIdentifier,
    typename SideStrategy,
    typename RangeOut
>
inline void copy_segments(Geometry const& geometry,
            SegmentIdentifier const& seg_id,
            signed_size_type to_index,
            SideStrategy const& strategy,
            RangeOut& range_out)
{
    concepts::check<Geometry const>();

    dispatch::copy_segments
        <
            tag_t<Geometry>,
            Reverse
        >::apply(geometry, seg_id, to_index, strategy, range_out);
}


}} // namespace boost::geometry


#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_COPY_SEGMENTS_HPP
