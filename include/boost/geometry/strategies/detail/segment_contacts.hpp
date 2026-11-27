// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_SEGMENT_CONTACTS_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_SEGMENT_CONTACTS_HPP

#include <cstddef>
#include <optional>
#include <type_traits>
#include <utility>

#include <boost/geometry/policies/relate/intersection_policy.hpp>
#include <boost/geometry/strategies/relate/intersection_types.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

enum class operand { first, second };
enum class endpoint { start, end };
enum class segment_site { start, interior, end, collapsed };
enum class contact_kind { point, overlap };

// Keep the turn policy's numerical data as the owner. Event views are
// borrowed from that result and do not copy or round its points.
template <typename SegmentPolicy, typename Result, typename A, typename B>
class segment_contact_result
{
    A m_first;
    B m_second;

public:
    Result data;

    template <typename Compute>
    segment_contact_result(Compute const& compute, A const& a, B const& b)
        : m_first(a), m_second(b), data(compute())
    {}

    struct contact_location
    {
        using point_type = typename Result::intersection_points_type::point_type;
        point_type const& value;
        A const& first;
        B const& second;

        point_type const& point() const { return value; }

        segment_site site_on(operand which) const
        {
            auto const site = [&](auto const& edge)
            {
                auto const& a = edge.subrange.at(0);
                auto const& b = edge.subrange.at(1);
                if (SegmentPolicy::equal(a, b)) return segment_site::collapsed;
                if (SegmentPolicy::equal(a, value)) return segment_site::start;
                return SegmentPolicy::equal(b, value) ? segment_site::end : segment_site::interior;
            };
            return which == operand::first ? site(first) : site(second);
        }
    };

    struct contact
    {
        segment_contact_result const* result;
        unsigned int first_index;

        contact_kind kind() const
        { return result->data.intersection_points.count == 2 ? contact_kind::overlap : contact_kind::point; }

        contact_location first() const
        { return {result->data.intersection_points.intersections[first_index], result->m_first, result->m_second}; }

        contact_location last() const
        {
            auto const index = kind() == contact_kind::overlap ? 1 - first_index : first_index;
            return {result->data.intersection_points.intersections[index], result->m_first, result->m_second};
        }
    };

    struct event_range
    {
        contact event;
        bool has_event;
        contact const* begin() const { return &event; }
        contact const* end() const { return &event + has_event; }
    };

    event_range events() const &
    {
        auto const& points = data.intersection_points;
        unsigned int const start = points.count == 2
            && SegmentPolicy::compare_along(m_first, points.intersections[0], points.intersections[1]) > 0;
        return {{this, start}, points.count != 0};
    }
    event_range events() const && = delete;

    std::optional<int> cached_side(operand op, endpoint end) const
    {
        // Only this result code promises all four side signs. In particular,
        // the default-initialized signs on a disjoint result are not witnesses.
        if (data.direction.how != 'i') return std::nullopt;
        auto const& signs = data.direction.sides;
        if (op == operand::first)
            return end == endpoint::start ? signs.template get<0, 0>() : signs.template get<0, 1>();
        return end == endpoint::start ? signs.template get<1, 0>() : signs.template get<1, 1>();
    }
};

template <typename T>
T const& contact_data(T const& result) { return result; }

template <typename S, typename R, typename A, typename B>
R const& contact_data(segment_contact_result<S, R, A, B> const& result) { return result.data; }

template <typename Strategy, typename Point>
struct cartesian_segment_topology
{
    using point_type = typename relate::services::intersection_point_type<Strategy, Point>::type;
    Strategy const& strategy;

    template <typename A, typename B>
    static bool equal(A const& a, B const& b) { return Strategy::points().equals(a, b); }

    template <typename Edge, typename Probe>
    int side(Edge const& edge, Probe const& probe) const
    { return strategy.side().apply(edge.subrange.at(0), edge.subrange.at(1), probe); }

    template <typename Edge, typename A, typename B>
    static int compare_along(Edge const& edge, A const& a, B const& b)
    {
        auto const points = Strategy::points();
        auto const direction = points.compare(edge.subrange.at(0), edge.subrange.at(1));
        return direction == 0 ? 0 : direction < 0 ? points.compare(a, b) : points.compare(b, a);
    }

    template <typename A, typename B>
    auto contacts(A const& a, B const& b) const
    {
        using storage = typename relate::services::intersection_result_type<Strategy, point_type>::type;
        using policy = policies::relate::segments_intersection_policy<storage>;
        return segment_contact_result<cartesian_segment_topology, typename policy::return_type, A, B>(
            [&] { return strategy.relate().apply(a.subrange, b.subrange, policy()); }, a, b);
    }
};

}}}} // namespace boost::geometry::strategies::detail

#endif
