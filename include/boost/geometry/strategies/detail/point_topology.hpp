// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_POINT_TOPOLOGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_POINT_TOPOLOGY_HPP

#include <boost/geometry/policies/compare.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Strategy>
class point_topology
{
    template <typename S, typename A, typename B>
    static auto equal(S const& strategy, A const& a, B const& b, int)
        -> decltype(strategy.points().equals(a, b))
    {
        return strategy.points().equals(a, b);
    }

    template <typename S, typename A, typename B>
    static bool equal(S const& strategy, A const& a, B const& b, long)
    {
        return strategy.relate(a, b).apply(a, b);
    }

    template <typename S, typename A, typename B>
    static auto less(S const& strategy, A const& a, B const& b, int)
        -> decltype(strategy.points().compare(a, b) < 0)
    {
        return strategy.points().compare(a, b) < 0;
    }

    template <typename S, typename A, typename B>
    static bool less(S const&, A const& a, B const& b, long)
    {
        return geometry::less<void, -1, S>()(a, b);
    }

public:
    explicit point_topology(Strategy const& strategy) : m_strategy(&strategy) {}

    template <typename A, typename B>
    bool equals(A const& a, B const& b) const
    {
        return equal(*m_strategy, a, b, 0);
    }

    template <typename A, typename B>
    bool operator()(A const& a, B const& b) const
    {
        return less(*m_strategy, a, b, 0);
    }

private:
    Strategy const* m_strategy;
};

}}}}

#endif
