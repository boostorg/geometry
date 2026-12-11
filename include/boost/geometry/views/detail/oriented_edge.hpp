// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_VIEWS_DETAIL_ORIENTED_EDGE_HPP
#define BOOST_GEOMETRY_VIEWS_DETAIL_ORIENTED_EDGE_HPP

#include <cstddef>

namespace boost { namespace geometry { namespace detail
{

// An oriented subrange may contain temporary points; the original source
// and its oriented index identify the edge independently of those points.
template <bool Reverse, typename SubRange, typename Source>
struct oriented_edge
{
    using point_type = typename SubRange::point_type;
    static constexpr bool reversed = Reverse;

    SubRange const& subrange;
    Source const& source;
    std::size_t index;

    decltype(auto) at(std::size_t i) const { return subrange.at(i); }
    std::size_t size() const { return subrange.size(); }
    bool is_first_segment() const { return subrange.is_first_segment(); }
    bool is_last_segment() const { return subrange.is_last_segment(); }
};

template <bool Reverse, typename SubRange, typename Source>
oriented_edge<Reverse, SubRange, Source>
make_oriented_edge(SubRange const& subrange, Source const& source, std::size_t index)
{
    return {subrange, source, index};
}

}}}

#endif
