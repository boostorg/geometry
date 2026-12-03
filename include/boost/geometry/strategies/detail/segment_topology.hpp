// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_SEGMENT_TOPOLOGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_SEGMENT_TOPOLOGY_HPP

#include <utility>

#include <boost/geometry/strategies/detail/approximately_equals.hpp>
#include <boost/geometry/strategies/detail/distance_measure.hpp>
#include <boost/geometry/strategies/detail/position_code.hpp>
#include <boost/geometry/util/select_most_precise.hpp>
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

    template <typename A, typename B, typename P>
    static int direction(A const& a, B const& b, P const& p)
    {
        return direction_code<typename Strategy::cs_tag>(a, b, p);
    }

    template <typename Point>
    static bool same_turn_point(Point const& a, Point const& b)
    {
        // Preserve the graph's legacy comparison, which uses at least double.
        using coordinate = typename select_most_precise<coordinate_type_t<Point>, double>::type;
        static coordinate const multiplier
            = common_approximately_equals_epsilon_multiplier<coordinate>::value();
        return approximately_equals(a, b, multiplier);
    }

    template <typename Point>
    static bool same_source_vertex(Point const& a, Point const& b)
    {
        return geometry::get<0>(a) == geometry::get<0>(b)
            && geometry::get<1>(a) == geometry::get<1>(b);
    }

    template <typename Ratio>
    static int compare_position(Ratio const& a, Ratio const& b)
    {
        return a == b ? 0 : a < b ? -1 : 1;
    }

    template <typename Ratio, typename Point>
    static int compare_position(Ratio const& a, Ratio const& b, Point const& p, Point const& q)
    {
        using point_equality = decltype(std::declval<Strategy const&>().relate(p, q));
        return math::equals(a, b) && point_equality::apply(p, q) ? 0 : a < b ? -1 : 1;
    }

    template <typename P, typename Side>
    static int position(P const& a, P const& b, P const& p, Side const& side)
    {
        return get_position_code(a, b, p, side);
    }

    template <typename A, typename P>
    auto signed_distance(A const& a, A const& b, P const& p) const
    {
        return get_distance_measure(a, b, p, m_strategy);
    }

    // Legacy turn verification uses coordinate distance, not a surface metric.
    template <typename A, typename B>
    static auto squared_distance(A const& a, B const& b)
    {
        using coordinate = typename select_coordinate_type<A, B>::type;
        coordinate const dx = geometry::get<0>(a) - geometry::get<0>(b);
        coordinate const dy = geometry::get<1>(a) - geometry::get<1>(b);
        coordinate const result = dx * dx + dy * dy;
        return result;
    }

    template <typename A, typename B>
    static bool coincident(A const& a, B const& b)
    {
        auto const value = squared_distance(a, b);
        return math::equals(value, decltype(value)(0));
    }

private:
    Strategy const& m_strategy;
};

}}}}

#endif
