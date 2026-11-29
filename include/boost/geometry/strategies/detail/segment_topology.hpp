// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_SEGMENT_TOPOLOGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_SEGMENT_TOPOLOGY_HPP

#include <boost/geometry/views/detail/oriented_edge.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Strategy>
class segment_topology
{
    template <typename SubRange>
    static SubRange const& subrange(SubRange const& range) { return range; }

    template <bool Reverse, typename SubRange, typename Source>
    static SubRange const& subrange(geometry::detail::oriented_edge<Reverse, SubRange, Source> const& edge)
    {
        return edge.subrange;
    }

public:
    explicit segment_topology(Strategy const& strategy) : m_strategy(strategy) {}

    template <typename A, typename B, typename Policy>
    decltype(auto) contacts(A const& a, B const& b, Policy const& policy) const
    {
        return m_strategy.relate().apply(subrange(a), subrange(b), policy);
    }

private:
    Strategy const& m_strategy;
};

}}}}

#endif
