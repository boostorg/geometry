// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_VIEWS_DETAIL_ORIENTED_EDGE_HPP
#define BOOST_GEOMETRY_VIEWS_DETAIL_ORIENTED_EDGE_HPP

#include <cstddef>

namespace boost { namespace geometry { namespace detail
{

// The subrange supplies the oriented span (and any lookahead). The source
// and oriented index identify it even when the subrange uses temporary points.
template <bool Reverse, typename SubRange, typename Source>
struct oriented_edge
{
    static constexpr bool reversed = Reverse;
    SubRange const& subrange;
    Source const& source;
    std::size_t index;
};

template <bool Reverse, typename SubRange, typename Source>
auto make_oriented_edge(SubRange const& subrange, Source const& source, std::size_t index)
    -> oriented_edge<Reverse, SubRange, Source>
{
    return {subrange, source, index};
}

}}} // namespace boost::geometry::detail

#endif
