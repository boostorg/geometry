// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2007-2012 Barend Gehrels, Amsterdam, the Netherlands.
// Copyright (c) 2023 Adam Wulkiewicz, Lodz, Poland.

// This file was modified by Oracle on 2014-2024.
// Modifications copyright (c) 2014-2024 Oracle and/or its affiliates.
// Contributed and/or modified by Vissarion Fysikopoulos, on behalf of Oracle
// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_APPEND_NO_DUPS_OR_SPIKES_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_APPEND_NO_DUPS_OR_SPIKES_HPP


#include <type_traits>

#include <boost/type_traits/make_void.hpp>
#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>
#include <boost/range/size.hpp>

#include <boost/geometry/algorithms/append.hpp>
#include <boost/geometry/util/convert_point_to_point.hpp>
#include <boost/geometry/algorithms/detail/point_is_spike_or_equal.hpp>
#include <boost/geometry/algorithms/detail/equals/point_point.hpp>

#include <boost/geometry/core/closure.hpp>

#include <boost/geometry/util/constexpr.hpp>

#include <boost/geometry/util/range.hpp>


namespace boost { namespace geometry
{


#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace overlay
{

struct ordinary_tail_edge
{
    template <typename Range>
    void restore(Range&) const {}
};

template <typename Range, typename = void>
struct tail_edges : std::false_type
{
    static ordinary_tail_edge save(Range const&, std::size_t) { return {}; }
};

template <typename Range>
struct tail_edges<Range, boost::void_t<typename Range::tail_edge>> : std::true_type
{
    static auto save(Range const& range, std::size_t index)
    { return typename Range::tail_edge(range, index); }
};

enum class tail_edit { keep, remove_middle, equal_first, equal_second };

template <typename Range, typename Point, typename Strategy, typename Append, typename Decide>
inline void append_and_remove_tail(Range& range, Point const& point, Strategy const& strategy,
                                  Append const& append, Decide const& decide)
{
    if (boost::size(range) == 1
        && detail::equals::equals_point_point(range::front(range), point, strategy))
        return;

    append(range, point);
    // Removing one vertex can expose another removable vertex.
    while (boost::size(range) >= 3)
    {
        auto const end = boost::end(range);
        auto const edit = decide(*(end - 3), *(end - 2), point);
        if (edit == tail_edit::keep) break;
        auto const size = boost::size(range);
        // Reuse the incoming edge of a surviving equal vertex, not that of
        // the duplicate or of the canceled spike.
        auto const incoming = tail_edges<Range>::save(range, size -
            (edit == tail_edit::equal_first ? 3 : edit == tail_edit::equal_second ? 2 : 1));
        traits::resize<Range>::apply(range, size - 2);
        append(range, point);
        incoming.restore(range);
    }
}

template <typename Range, typename Point, typename Strategy, bool RemoveSpikes>
inline void append_cleaned(Range& range, Point const& point, Strategy const& strategy,
                           std::true_type, std::integral_constant<bool, RemoveSpikes>)
{
    // The input may be a vertex of the range (in particular its closing
    // vertex). Hold the handle by value while resizing or appending.
    using value = typename boost::range_value<Range>::type;
    value candidate;
    geometry::detail::conversion::convert_point_to_point(point, candidate);
    auto const side = strategy.side();
    append_and_remove_tail(range, candidate, strategy,
        [](auto& r, auto const& p) { traits::push_back<Range>::apply(r, p); },
        [&](auto const& a, auto const& b, auto const& p)
        {
            // A nonzero exact determinant also certifies distinct vertices.
            if (side.apply(a, b, p) != 0) return tail_edit::keep;
            if (detail::equals::equals_point_point(a, p, strategy)) return tail_edit::equal_first;
            if (detail::equals::equals_point_point(b, p, strategy)) return tail_edit::equal_second;
            return RemoveSpikes && side.direction_code(a, b, p) >= 1
                ? tail_edit::keep : tail_edit::remove_middle;
        });
}

template <typename Range, typename Point, typename Strategy>
inline void append_cleaned(Range& range, Point const& point,
                           Strategy const& strategy, std::false_type, std::true_type)
{
#ifdef BOOST_GEOMETRY_DEBUG_INTERSECTION
    std::cout << "  add: ("
        << geometry::get<0>(point) << ", " << geometry::get<1>(point) << ")"
        << std::endl;
#endif
    auto append = [](auto& r, auto const& p)
    {
        using point_t = typename boost::range_value<Range>::type;
        point_t rp;
        geometry::detail::conversion::convert_point_to_point(p, rp);
        traits::push_back<Range>::apply(r, std::move(rp));
    };

    append_and_remove_tail(range, point, strategy, append,
        [&](auto const& a, auto const& b, auto const& p)
    {
        return point_is_spike_or_equal(p, a, b, strategy.side()) ? tail_edit::remove_middle : tail_edit::keep;
    });
}

template <typename Range, typename Point, typename Strategy>
inline void append_cleaned(Range& range, Point const& point,
                           Strategy const& strategy, std::false_type, std::false_type)
{
    // Stricter version, not allowing any point in a linear row
    // (spike, continuation or same point)

    auto const append = [](Range& r, Point const& p) { traits::push_back<Range>::apply(r, p); };
    append_and_remove_tail(range, point, strategy, append,
        [&](auto const& a, auto const& b, auto const& p)
    {
        return point_is_collinear(p, a, b, strategy.side()) ? tail_edit::remove_middle : tail_edit::keep;
    });
}

template <typename Range, typename Point, typename Strategy>
inline void append_no_dups_or_spikes(Range& range, Point const& point, Strategy const& strategy)
{
    append_cleaned(range, point, strategy, tail_edges<Range>{}, std::true_type{});
}

template <typename Range, typename Point, typename Strategy>
inline void append_no_collinear(Range& range, Point const& point, Strategy const& strategy)
{
    append_cleaned(range, point, strategy, tail_edges<Range>{}, std::false_type{});
}

template <typename Ring>
struct ordinary_closing_edge
{
    static void erase_first(Ring& ring) { range::erase(ring, boost::begin(ring)); }
    static void restore(Ring&, bool) {}
};

template <typename Ring>
auto save_closing_edge(Ring const& ring, int) -> typename Ring::closing_edge
{
    return typename Ring::closing_edge(ring);
}

template <typename Ring>
ordinary_closing_edge<Ring> save_closing_edge(Ring const&, ...) { return {}; }

template <bool Reclose, typename Ring>
inline void trim_closure(Ring& ring)
{
    auto const edge = save_closing_edge(ring, 0);
    if (Reclose) edge.erase_first(ring);
    range::pop_back(ring);
    if (Reclose) range::push_back(ring, range::front(ring));
    edge.restore(ring, Reclose);
}

// Traversal explicitly closes rings before cleaning the closure.
template <typename Ring, typename Strategy>
inline void remove_spikes_at_closure(Ring& ring, Strategy const& strategy)
{
    while (boost::size(ring) >= core_detail::closure::minimum_ring_size<closed>::value)
    {
        auto const first = boost::begin(ring);
        if (!point_is_collinear(*(first + 1), *(boost::end(ring) - 2), *first, strategy.side())) break;
        trim_closure<true>(ring);
    }
}

template <typename Ring, typename Strategy>
inline void fix_closure(Ring& ring, Strategy const& strategy)
{
    if BOOST_GEOMETRY_CONSTEXPR (geometry::closure<Ring>::value == geometry::open)
    {
        if (! boost::empty(ring)
            && detail::equals::equals_point_point(range::front(ring), range::back(ring), strategy))
        {
            // Correct closure: traversal automatically closes rings.
            // Depending on the geometric configuration,
            // remove_spikes_at_closure can remove the closing point.
            // But it does not always do that. Therefore it is corrected here explicitly.
            trim_closure<false>(ring);
        }
    }
}


}} // namespace detail::overlay
#endif // DOXYGEN_NO_DETAIL


}} // namespace boost::geometry


#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_APPEND_NO_DUPS_OR_SPIKES_HPP
