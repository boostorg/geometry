// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2007-2012 Barend Gehrels, Amsterdam, the Netherlands.

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_TRAVERSAL_INFO_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_TRAVERSAL_INFO_HPP

#include <type_traits>
#include <boost/geometry/algorithms/detail/overlay/turn_info.hpp>
#include <boost/geometry/algorithms/detail/overlay/enrichment_info.hpp>
#include <boost/geometry/algorithms/detail/overlay/segment_identifier.hpp>


namespace boost { namespace geometry
{

#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace overlay
{


template <typename Point, typename SegmentRatio,
          typename ComparableDistance = coordinate_type_t<Point>>
struct traversal_turn_operation : public turn_operation<Point, SegmentRatio>
{
    enrichment_info<Point, ComparableDistance> enriched;
};

enum class continuation_order { separate, same, first, second };

template <bool Enable>
struct continuation_selection
{
    using orders_continuations = std::false_type;
};

template <>
struct continuation_selection<true>
{
    using orders_continuations = std::true_type;
    continuation_order continuation{continuation_order::separate};
};

template <typename Point, typename SegmentRatio,
          typename ComparableDistance = coordinate_type_t<Point>, bool OrderContinuations = false>
struct traversal_turn_info
    : public turn_info
                <
                    Point,
                    SegmentRatio,
                    traversal_turn_operation
                        <Point, SegmentRatio, std::conditional_t<OrderContinuations, void, ComparableDistance>>
                >,
      public continuation_selection<OrderContinuations>
{};



}} // namespace detail::overlay
#endif //DOXYGEN_NO_DETAIL


}} // namespace boost::geometry


#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_TRAVERSAL_INFO_HPP
