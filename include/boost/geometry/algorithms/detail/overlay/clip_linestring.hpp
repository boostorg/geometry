// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2007-2015 Barend Gehrels, Amsterdam, the Netherlands.

// This file was modified by Oracle on 2015-2024.
// Modifications copyright (c) 2015-2024 Oracle and/or its affiliates.
// Contributed and/or modified by Vissarion Fysikopoulos, on behalf of Oracle
// Contributed and/or modified by Menelaos Karavelas, on behalf of Oracle
// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CLIP_LINESTRING_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CLIP_LINESTRING_HPP

#include <cstddef>
#include <type_traits>

#include <boost/range/begin.hpp>
#include <boost/range/empty.hpp>
#include <boost/range/end.hpp>


#include <boost/geometry/algorithms/detail/overlay/append_no_duplicates.hpp>
#include <boost/geometry/core/mutable_range.hpp>
#include <boost/geometry/core/point_type.hpp>
#include <boost/geometry/strategies/cartesian/clip.hpp>
#include <boost/geometry/util/type_traits.hpp>
#include <boost/geometry/views/identity_view.hpp>
#include <boost/geometry/views/segment_view.hpp>

namespace boost { namespace geometry
{

#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace intersection
{

template <typename Range>
inline void set_clipped_edge(Range&, bool) {}

template <typename Range, typename Result>
inline auto set_clipped_edge(Range& range, Result const& result)
    -> decltype(result.set_output_edge(range))
{
    result.set_output_edge(range);
}

/*!
    \brief Clips a linestring or segment with a box
    \details Sends the resulting linestrings to the specified output iterator.
    \tparam OutputLinestring type of the output linestrings
    \tparam OutputIterator an output iterator which outputs linestrings
    \tparam Source original linestring or segment
    \tparam Clipper clipping policy bound to the box
*/
template
<
    typename OutputLinestring,
    typename OutputIterator,
    typename Source,
    typename Clipper
>
OutputIterator clip_range_with_box(Source const& source, OutputIterator out,
                                   Clipper const& clipping)
{
    using range_type = std::conditional_t
        <
            util::is_segment<Source>::value,
            geometry::segment_view<Source>,
            geometry::identity_view<Source const>
        >;
    range_type const range(source);
    auto vertex = boost::begin(range);
    auto const end = boost::end(range);
    if (vertex == end)
    {
        return out;
    }

    using point_type = point_type_t<OutputLinestring>;

    OutputLinestring line_out;
    auto const finish = [&]
    {
        if (!boost::empty(line_out))
        {
            *out++ = line_out;
            traits::clear<OutputLinestring>::apply(line_out);
        }
    };

    std::size_t index = 0;
    for (auto previous = vertex++;
            vertex != end;
            ++previous, ++vertex, ++index)
    {
        point_type p1, p2;

        // Clip the segment. Five situations:
        // 1. Segment is invisible, finish line if any (shouldn't occur)
        // 2. Segment is completely visible. Add (p1)-p2 to line
        // 3. Point 1 is invisible (clipped), point 2 is visible. Start new line from p1-p2...
        // 4. Point 1 is visible, point 2 is invisible (clipped). End the line with ...p2
        // 5. Point 1 and point 2 are both invisible (clipped). Start/finish an independant line p1-p2
        //
        // This results in:
        // a. if p1 is clipped, start new line
        // b. if segment is partly or completely visible, add the segment
        // c. if p2 is clipped, end the line

        bool c1 = false;
        bool c2 = false;
        auto const clipped = clipping.clip_segment(source, index, *previous, *vertex, p1, p2, c1, c2);
        if (!clipped)
        {
            finish();
        }
        else
        {
            // a. If necessary, finish the line and add a start a new one
            if (c1)
            {
                finish();
            }

            // b. Add p1 only if it is the first point, then add p2
            if (boost::empty(line_out))
            {
                detail::overlay::append_with_duplicates(line_out, p1);
            }
            set_clipped_edge(line_out, clipped);
            detail::overlay::append_no_duplicates(line_out, p2,
                                                  clipping.get_equals_point_point_strategy());

            // c. If c2 is clipped, finish the line
            if (c2)
            {
                finish();
            }
        }

    }

    // Add last part
    finish();
    return out;
}

}} // namespace detail::intersection
#endif // DOXYGEN_NO_DETAIL

}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CLIP_LINESTRING_HPP
