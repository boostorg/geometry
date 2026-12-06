// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_RING_TOPOLOGY_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_RING_TOPOLOGY_HPP

#include <algorithm>
#include <cstddef>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>

#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>
#include <boost/range/size.hpp>
#include <boost/variant2/variant.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_ring.hpp>
#include <boost/geometry/core/closure.hpp>
#include <boost/geometry/core/exterior_ring.hpp>
#include <boost/geometry/core/interior_rings.hpp>
#include <boost/geometry/core/point_order.hpp>
#include <boost/geometry/core/tag.hpp>

namespace boost { namespace geometry { namespace detail { namespace overlay
{ namespace ring_topology
{

// Cartesian straight-segment topology. The kernel supplies coordinate order,
// point equality, orientation and, for containment, an exact midpoint.
struct analysis_result
{
    bool valid = false;
    bool clockwise = false;
    int direction = 0;
};

struct edge
{
    std::size_t first, second;
    std::ptrdiff_t flow;
};

template <typename Point>
struct boundary
{
    std::vector<Point> points;
    std::vector<edge> edges;
    bool closed = true;
    int order = 1;
    std::size_t min_x = 0, max_x = 0, min_y = 0, max_y = 0;
};

template <typename Point, typename Predicates>
void find_extrema(boundary<Point>& result, Predicates const& predicates)
{
    for (std::size_t i = 1; i < result.points.size(); ++i)
    {
        if (predicates.template compare<0>(result.points[i], result.points[result.min_x]) < 0) result.min_x = i;
        if (predicates.template compare<0>(result.points[i], result.points[result.max_x]) > 0) result.max_x = i;
        if (predicates.template compare<1>(result.points[i], result.points[result.min_y]) < 0) result.min_y = i;
        if (predicates.template compare<1>(result.points[i], result.points[result.max_y]) > 0) result.max_y = i;
    }
}

template <typename A, typename B, typename P, typename Predicates>
inline bool on_segment(A const& a, B const& b, P const& point, Predicates const& predicates)
{
    return predicates.side(a, b, point) == 0
        && predicates.template compare<0>(a, point)
            * predicates.template compare<0>(b, point) <= 0
        && predicates.template compare<1>(a, point)
            * predicates.template compare<1>(b, point) <= 0;
}

template <bool Closed, typename Iterator, typename Read, typename Predicates>
bool try_calculate_point_order_at_minimum(Iterator first, Iterator end, Iterator& minimum,
    int order, analysis_result& result, Read const& read, Predicates const& predicates)
{
    if (first == end) { result = {}; return true; }
    auto tail = first, before_tail = first;
    std::size_t count = 0;
    for (auto it = first; it != end; ++it) { before_tail = tail; tail = it; ++count; }
    auto logical_end = end, logical_last = tail;
    if (count > 1 && predicates.equal(read(first), read(tail)))
    {
        logical_end = tail;
        logical_last = before_tail;
        --count;
    }
    else if (Closed) return false;
    if (count < 3) return false;
    minimum = first;
    auto previous = logical_last, minimum_previous = logical_last;
    std::size_t occurrences = 0;
    for (auto it = first; it != logical_end; ++it)
    {
        int const comparison = predicates.compare(read(it), read(minimum));
        if (comparison < 0) { minimum = it; minimum_previous = previous; occurrences = 1; }
        else if (comparison == 0) ++occurrences;
        previous = it;
    }
    if (occurrences != 1) return false;
    auto next = minimum;
    if (++next == logical_end) next = first;
    int const turn = predicates.side(read(minimum_previous), read(minimum), read(next));
    if (turn == 0) return false;
    bool const clockwise = turn < 0;
    result = {true, clockwise, (clockwise ? 1 : -1)
        * order};
    return true;
}

template <typename Point, typename Predicates>
inline bool certify_simple_cycle(boundary<Point> const& input, Predicates const& predicates)
{
    auto const n = input.points.size();
    if (!input.closed || n < 3 || input.edges.size() != n) return false;

    if (n == 3)
    {
        // append(ring) supplies one cyclic edge per vertex. Three
        // noncollinear points give three distinct, nonoverlapping segments
        // and no vertex in an edge interior, regardless of winding.
        return predicates.side(input.points[0], input.points[1], input.points[2]) != 0;
    }

    auto const extrema = std::minmax_element(input.points.begin(), input.points.end(),
        [&](auto const& a, auto const& b) { return predicates.compare(a, b) < 0; });
    auto const first = static_cast<std::size_t>(extrema.first - input.points.begin());
    auto const last = static_cast<std::size_t>(extrema.second - input.points.begin());
    auto chain = [&](bool forward, int& side)
    {
        auto i = first;
        while (i != last)
        {
            auto const next = forward ? (i + 1 == n ? 0 : i + 1) : (i == 0 ? n - 1 : i - 1);
            if (predicates.compare(input.points[i], input.points[next]) >= 0) return false;
            if (next != last)
            {
                int const s = predicates.side(*extrema.first, *extrema.second, input.points[next]);
                if (s == 0 || (side != 0 && s != side)) return false;
                side = s;
            }
            i = next;
        }
        return true;
    };
    int forward_side = 0, backward_side = 0;
    if (!chain(true, forward_side) || !chain(false, backward_side)
        || forward_side == backward_side) return false;
    // Along either strictly ordered chain, a nonadjacent segment cannot share
    // a lexicographic interval. The chains are on opposite open sides of the
    // endpoint chord (one may be the chord), so meet only at the endpoints.
    // Both point location and residual ordering retain the input edge flow:
    // the no-cancellation certificate is independent of winding.
    return true;
}

template <bool Simple, typename Point, typename Predicates>
inline boundary<Point> residual_impl(boundary<Point> const& input, Predicates const& predicates)
{
    boundary<Point> result;
    result.closed = input.closed;
    result.order = input.order;
    std::vector<std::size_t> order(input.points.size()), mapping(input.points.size());
    for (std::size_t i = 0; i != order.size(); ++i) order[i] = i;
    std::sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b)
        { return predicates.compare(input.points[a], input.points[b]) < 0; });
    for (auto index : order)
    {
        if (Simple || result.points.empty() || !predicates.equal(result.points.back(), input.points[index]))
            result.points.push_back(input.points[index]);
        mapping[index] = result.points.size() - 1;
    }
    std::vector<std::size_t> cuts;
    for (auto const& original : input.edges)
    {
        auto const a = mapping[original.first], b = mapping[original.second];
        if (a == b) continue;
        if (Simple)
        {
            // No other vertex lies on this edge and no other edge overlaps
            // it. Preserve the original residual's lexicographic edge order.
            auto const sign = a < b ? original.flow : -original.flow;
            result.edges.push_back({(std::min)(a, b), (std::max)(a, b), sign});
        }
        else
        {
            cuts.clear();
            for (std::size_t i = 0; i != result.points.size(); ++i)
                if (on_segment(result.points[a], result.points[b], result.points[i], predicates)) cuts.push_back(i);
            // Lexicographic vertex indices run monotonically along every segment.
            auto const sign = a < b ? original.flow : -original.flow;
            for (std::size_t i = 1; i < cuts.size(); ++i)
                result.edges.push_back({cuts[i - 1], cuts[i], sign});
        }
    }
    std::sort(result.edges.begin(), result.edges.end(), [](edge const& a, edge const& b)
    {
        return a.first < b.first || (a.first == b.first && a.second < b.second);
    });
    if (!Simple)
    {
        std::size_t write = 0;
        for (std::size_t i = 0; i < result.edges.size();)
        {
            auto current = result.edges[i++];
            while (i < result.edges.size() && result.edges[i].first == current.first
                && result.edges[i].second == current.second) current.flow += result.edges[i++].flow;
            if (current.flow != 0) result.edges[write++] = current;
        }
        result.edges.resize(write);
    }
    find_extrema(result, predicates);
    return result;
}

template <typename Point, typename Predicates>
inline analysis_result calculate_point_order(boundary<Point> const& input,
    Point& representative, Predicates const& predicates)
{
    using result_type = analysis_result;
    if (input.points.empty() || input.edges.empty() || !input.closed) return {};
    auto const minimum = static_cast<std::size_t>(std::min_element(input.points.begin(), input.points.end(),
        [&](auto const& a, auto const& b) { return predicates.compare(a, b) < 0; }) - input.points.begin());
    representative = input.points[minimum];
    struct ray { std::size_t neighbor; std::ptrdiff_t flow; };
    std::vector<ray> rays;
    for (auto const& edge : input.edges)
    {
        if (predicates.equal(input.points[edge.first], representative)) rays.push_back({edge.second, edge.flow});
        if (predicates.equal(input.points[edge.second], representative)) rays.push_back({edge.first, -edge.flow});
    }
    std::sort(rays.begin(), rays.end(), [&](ray const& a, ray const& b)
    {
        return predicates.side(representative, input.points[a.neighbor], input.points[b.neighbor]) > 0;
    });
    // All rays lie in the right half-plane at the lexicographic minimum.
    // Reduce each geometric ray, not just adjacent edges of the input walk:
    // spikes and repeated reverse traversals must not choose its orientation.
    for (std::size_t i = 0; i < rays.size();)
    {
        auto const neighbor = rays[i].neighbor;
        std::ptrdiff_t flow = 0;
        do { flow += rays[i++].flow; }
        while (i < rays.size()
            && predicates.side(representative, input.points[neighbor], input.points[rays[i].neighbor]) == 0);
        if (flow != 0)
        {
            bool const clockwise = flow < 0;
            return result_type{true, clockwise, (clockwise ? 1 : -1) * input.order};
        }
    }
    // The extreme may belong solely to a canceled excursion. Splitting at
    // every existing vertex handles reverse edges with unequal subdivisions.
    auto const reduced = residual_impl<false>(input, predicates);
    if (reduced.edges.empty()) return {};
    auto const minimum_vertex = reduced.edges.front().first;
    auto chosen = reduced.edges.front();
    representative = reduced.points[minimum_vertex];
    for (auto const& edge : reduced.edges)
    {
        if (edge.first != minimum_vertex) break;
        if (predicates.side(representative, reduced.points[edge.second], reduced.points[chosen.second]) > 0)
            chosen = edge;
    }
    bool const clockwise = chosen.flow < 0;
    return result_type{true, clockwise, (clockwise ? 1 : -1) * input.order};
}

template <typename Query, typename Predicates, typename Scan>
inline int winding_location(Query const& point, Predicates const& predicates, Scan const& scan)
{
    std::ptrdiff_t winding = 0;
    auto const visit = [&](auto const& a, auto const& b, std::ptrdiff_t flow)
    {
        int const ay = predicates.template compare<1>(a, point);
        int const by = predicates.template compare<1>(b, point);
        if (ay * by > 0) return false;
        int const side = predicates.side(a, b, point);
        if (side == 0 && predicates.template compare<0>(a, point)
            * predicates.template compare<0>(b, point) <= 0) return true;
        if (ay <= 0 && by > 0 && side > 0) winding += flow;
        else if (ay > 0 && by <= 0 && side < 0) winding -= flow;
        return false;
    };
    return scan(visit) ? 0 : winding == 0 ? -1 : 1;
}

template <typename Point, typename Query, typename Predicates>
inline int locate_residual(Query const& point, boundary<Point> const& ring, Predicates const& predicates)
{
    if (ring.points.empty() || predicates.template compare<0>(point, ring.points[ring.min_x]) < 0
        || predicates.template compare<0>(point, ring.points[ring.max_x]) > 0
        || predicates.template compare<1>(point, ring.points[ring.min_y]) < 0
        || predicates.template compare<1>(point, ring.points[ring.max_y]) > 0) return -1;
    return winding_location(point, predicates, [&](auto const& visit)
    {
        return std::any_of(ring.edges.begin(), ring.edges.end(), [&](edge const& e)
        {
            return visit(ring.points[e.first], ring.points[e.second], e.flow);
        });
    });
}

template <typename Iterator, typename Point, typename Predicates, typename Visit>
bool visit_ring_edges(Iterator it, Iterator end, Point& previous,
                      Predicates const& predicates, Visit const& visit)
{
    for (; it != end; ++it)
    {
        auto next = predicates.template vertex<Point>(it);
        if (visit(previous, next, 1)) return true;
        previous = std::move(next);
    }
    return false;
}

template <typename Ring, typename Predicates, typename Visit>
bool visit_source_edges(Ring const& ring, Predicates const& predicates, Visit const& visit, ring_tag)
{
    auto it = boost::begin(ring);
    auto const end = boost::end(ring);
    if (it == end) return false;
    using Point = typename Predicates::template point_type<Ring>;
    auto const first = predicates.template vertex<Point>(it);
    auto previous = first;
    return visit_ring_edges(++it, end, previous, predicates, visit)
        || (geometry::closure<Ring>::value == geometry::open && visit(previous, first, 1));
}

template <typename Box, typename Predicates, typename Visit>
bool visit_source_edges(Box const& box, Predicates const& predicates, Visit const& visit, box_tag)
{
    auto const first = predicates.corner(box, 0);
    auto previous = first;
    for (std::size_t i = 1; i < 4; ++i)
    {
        auto next = predicates.corner(box, i);
        if (visit(previous, next, 1)) return true;
        previous = std::move(next);
    }
    return visit(previous, first, 1);
}

template <typename Predicates, typename Point, typename Ring>
inline void append(boundary<Point>& result, Ring const& ring, Predicates const& predicates, ring_tag)
{
    auto const begin = result.points.size();
    for (auto it = boost::begin(ring); it != boost::end(ring); ++it)
    {
        auto point = predicates.template vertex<Point>(it);
        if (result.points.size() == begin || !predicates.equal(result.points.back(), point))
            result.points.push_back(std::move(point));
    }
    auto end = result.points.size();
    if (end - begin < 2) return;
    if (predicates.equal(result.points[begin], result.points[end - 1]))
    {
        result.points.pop_back();
        --end;
    }
    else if (geometry::closure<Ring>::value == geometry::closed)
    {
        result.closed = false;
        return;
    }
    if (end - begin < 2) return;
    for (auto i = begin; i != end; ++i)
        result.edges.push_back({i, i + 1 == end ? begin : i + 1, 1});
}

template <typename Predicates, typename Point, typename Polygon>
inline void append(boundary<Point>& result, Polygon const& polygon, Predicates const& predicates, polygon_tag)
{
    append(result, geometry::exterior_ring(polygon), predicates, ring_tag());
    for (auto const& ring : geometry::interior_rings(polygon)) append(result, ring, predicates, ring_tag());
}

template <typename Predicates, typename Point, typename Box>
inline void append(boundary<Point>& result, Box const& box, Predicates const& predicates, box_tag)
{
    auto const low = predicates.corner(box, 0);
    auto const high = predicates.corner(box, 2);
    if (predicates.template compare<0>(low, high) >= 0
        || predicates.template compare<1>(low, high) >= 0) return;
    auto const offset = result.points.size();
    for (std::size_t i = 0; i != 4; ++i) result.points.push_back(predicates.corner(box, i));
    for (std::size_t i = 0; i != 4; ++i)
        result.edges.push_back({offset + i, offset + (i + 1) % 4, 1});
}

template <typename Predicates, typename Geometry>
inline auto make_boundary(Geometry const& geometry, Predicates const& predicates)
{
    boundary<typename Predicates::template point_type<Geometry>> result;
    result.order = geometry::point_order<Geometry>::value == geometry::clockwise ? 1 : -1;
    append(result, geometry, predicates, geometry::tag_t<Geometry>());
    return result;
}

// False requests the general path; an answered order can still be undetermined.
template <typename Predicates, typename Geometry, typename Point, typename Tag>
inline bool try_calculate_point_order(Geometry const&, Point&,
    analysis_result&, Predicates const&, Tag) { return false; }

template <typename Predicates, typename Ring, typename Point>
inline bool try_calculate_point_order(Ring const& ring, Point& representative,
    analysis_result& result, Predicates const& predicates, ring_tag)
{
    auto first = boost::begin(ring), end = boost::end(ring);
    auto const read = [&](auto const& it) { return predicates.template vertex<Point>(it); };
    auto minimum = first;
    if (!try_calculate_point_order_at_minimum<geometry::closure<Ring>::value == geometry::closed>(
            first, end, minimum, geometry::point_order<Ring>::value == geometry::clockwise ? 1 : -1,
            result, read, predicates))
        return false;
    if (result.valid) representative = predicates.template vertex<Point>(minimum);
    return true;
}

template <typename Predicates, typename Box, typename Point>
inline bool try_calculate_point_order(Box const& box, Point& representative,
    analysis_result& result, Predicates const& predicates, box_tag)
{
    auto const low = predicates.corner(box, 0);
    auto const high = predicates.corner(box, 2);
    if (predicates.template compare<0>(low, high) >= 0
        || predicates.template compare<1>(low, high) >= 0) result = {};
    else
    {
        representative = low;
        result = {true, true, geometry::point_order<Box>::value == geometry::clockwise ? 1 : -1};
    }
    return true;
}

template <typename Source, typename Predicates, typename Tag = geometry::tag_t<Source>>
struct winding_edge_scan
{
    template <typename Query, typename Visit>
    bool operator()(Query const&, Source const& source, Predicates const& predicates, Visit const& visit) const
    {
        return visit_source_edges(source, predicates, visit, Tag{});
    }
};

template <typename Ring, typename Predicates>
class winding_edge_scan<Ring, Predicates, ring_tag>
{
    using Point = typename Predicates::template point_type<Ring>;
    using iterator = typename boost::range_iterator<Ring const>::type;
    using interval = decltype(std::declval<Predicates const&>().template winding_bounds<1>(
        std::declval<Point const&>()));
    static constexpr std::size_t block_size = 8;

    struct block
    {
        iterator first, beyond;
        interval y;
    };
    mutable bool m_initialized = false;
    mutable interval m_x{}, m_y{};
    mutable iterator m_last{};
    mutable std::vector<block> m_blocks;

    static void expand(interval& bounds, interval const& next)
    {
        bounds.first = (std::min)(bounds.first, next.first);
        bounds.second = (std::max)(bounds.second, next.second);
    }

    static bool disjoint(interval const& a, interval const& b)
    {
        return a.second < b.first || b.second < a.first;
    }

    void prepare(Ring const& ring, Predicates const& predicates) const
    {
        m_initialized = true;
        auto const size = boost::size(ring);
        if (size == 0) return;
        bool const use_blocks = size > 4 * block_size;
        auto const block_limit = use_blocks ? block_size : size;
        auto it = boost::begin(ring);
        auto const end = boost::end(ring);
        auto const first = predicates.template vertex<Point>(it);
        m_x = predicates.template winding_bounds<0>(first);
        m_y = predicates.template winding_bounds<1>(first);
        auto y = m_y;
        for (m_last = it++; it != end;)
        {
            auto const start = m_last;
            auto bounds = y;
            for (std::size_t i = 0; i < block_limit && it != end; ++i)
            {
                auto const next = predicates.template vertex<Point>(it);
                expand(m_x, predicates.template winding_bounds<0>(next));
                y = predicates.template winding_bounds<1>(next);
                expand(bounds, y);
                m_last = it++;
            }
            expand(m_y, bounds);
            if (use_blocks) m_blocks.push_back({start, it, bounds});
        }
    }

public:
    template <typename Query, typename Visit>
    bool operator()(Query const& point, Ring const& ring, Predicates const& predicates, Visit const& visit) const
    {
        if (!m_initialized) prepare(ring, predicates);
        // The scan line may hit an endpoint, so the bounds must be closed.
        auto const y = predicates.template winding_bounds<1>(point);
        if (disjoint(y, m_y) || disjoint(predicates.template winding_bounds<0>(point), m_x))
            return false;
        if (m_blocks.empty()) return visit_source_edges(ring, predicates, visit, ring_tag{});
        for (auto const& entry : m_blocks)
        {
            if (disjoint(y, entry.y)) continue;
            auto previous = predicates.template vertex<Point>(entry.first);
            auto it = entry.first;
            if (visit_ring_edges(++it, entry.beyond, previous, predicates, visit)) return true;
        }
        return geometry::closure<Ring>::value == geometry::open
            && visit(predicates.template vertex<Point>(m_last),
                     predicates.template vertex<Point>(boost::begin(ring)), 1);
    }
};

template <typename Source, typename Predicates>
class prepared_boundary
{
    using tag = geometry::tag_t<Source>;
    using boundary_type = boundary<typename Predicates::template point_type<Source>>;
    Source const* m_source = nullptr;
    bool m_allow_certificate = false;
    mutable bool m_certified = std::is_same<tag, box_tag>::value;
    mutable std::unique_ptr<boundary_type> m_residual;
    winding_edge_scan<Source, Predicates> m_scan;

    void prepare_residual(Predicates const& predicates, bool for_probes) const
    {
        if (m_residual || (m_certified && !for_probes)) return;
        auto input = make_boundary(*m_source, predicates);
        if (!m_certified && m_allow_certificate
            && (input.points.size() == 3 || Predicates::template prefer_cycle_certificate<Source>::value))
            m_certified = certify_simple_cycle(input, predicates);
        if (for_probes || !m_certified)
            m_residual = std::make_unique<boundary_type>(m_certified
                ? residual_impl<true>(input, predicates) : residual_impl<false>(input, predicates));
    }

public:
    prepared_boundary() = default;

    prepared_boundary(Source const& source, bool allow_certificate)
        : m_source(&source), m_allow_certificate(allow_certificate)
    {}

    template <typename Query>
    int locate(Query const& point, Predicates const& predicates) const
    {
        int const location = winding_location(point, predicates, [&](auto const& visit)
        {
            return m_scan(point, *m_source, predicates, visit);
        });
        if (location != 0 || m_certified) return location;
        // A point on a canceled excursion need not be on the surviving ring.
        prepare_residual(predicates, false);
        return m_residual ? locate_residual(point, *m_residual, predicates) : 0;
    }

    boundary_type const& probe_edges(Predicates const& predicates) const
    {
        // Keep a subdivision-independent probe order when the first sample touches.
        prepare_residual(predicates, true);
        return *m_residual;
    }
};

template <typename Inner, typename Outer, typename Query, typename Predicates>
inline int classify(Inner const& inner, Outer const& outer, Query const& representative,
                    Predicates const& predicates)
{
    int const first = outer.locate(representative, predicates);
    if (first != 0) return first;
    auto const& reduced = inner.probe_edges(predicates);
    for (auto const& edge : reduced.edges)
    {
        auto const& a = reduced.points[edge.first];
        auto const& b = reduced.points[edge.second];
        int const vertex = outer.locate(a, predicates);
        if (vertex != 0) return vertex;
        int const middle = predicates.with_midpoint(a, b, [&](auto const& midpoint)
        {
            return outer.locate(midpoint, predicates);
        });
        if (middle != 0) return middle;
    }
    return 0;
}

template <typename Tag, typename Predicates, typename Geometry>
inline auto selected_source(ring_identifier const& id, Geometry const& geometry, bool allow_certificate)
{
    decltype(auto) ring = geometry::detail::overlay::get_ring<Tag>::apply(id, geometry);
    static_assert(std::is_lvalue_reference<decltype(ring)>::value,
                  "Selected boundary must refer to a stable ring");
    using ring_type = std::remove_reference_t<decltype(ring)>;
    return prepared_boundary<ring_type, Predicates>(ring, allow_certificate);
}

template <typename Predicates, typename Geometry1, typename Geometry2, typename Collection>
using selected_boundary = boost::variant2::variant<
    decltype(selected_source<geometry::tag_t<Geometry1>, Predicates>(
        std::declval<ring_identifier const&>(), std::declval<Geometry1 const&>(),
        false)),
    decltype(selected_source<geometry::tag_t<Geometry2>, Predicates>(
        std::declval<ring_identifier const&>(), std::declval<Geometry2 const&>(),
        false)),
    decltype(selected_source<void, Predicates>(
        std::declval<ring_identifier const&>(), std::declval<Collection const&>(),
        false))>;

template <typename Predicates, typename Geometry1, typename Geometry2, typename Collection>
inline auto make_selected_boundary(ring_identifier const& id, Geometry1 const& a,
                                   Geometry2 const& b, Collection const& collection,
                                   bool allow_certificate, Predicates const&)
{
    using result = selected_boundary<Predicates, Geometry1, Geometry2, Collection>;
    switch (id.source_index)
    {
    case 0: return result(boost::variant2::in_place_index_t<0>{},
        selected_source<geometry::tag_t<Geometry1>, Predicates>(id, a, allow_certificate));
    case 1: return result(boost::variant2::in_place_index_t<1>{},
        selected_source<geometry::tag_t<Geometry2>, Predicates>(id, b, allow_certificate));
    case 2: return result(boost::variant2::in_place_index_t<2>{},
        selected_source<void, Predicates>(id, collection, allow_certificate));
    }
    return result{};
}

template <typename Predicates, typename Geometry, typename Point>
inline analysis_result calculate_point_order(Geometry const& geometry, Point& representative,
    Predicates const& predicates)
{
    typename Predicates::template point_type<Geometry> value;
    analysis_result result;
    if (!try_calculate_point_order(geometry, value, result, predicates, geometry::tag_t<Geometry>()))
        result = calculate_point_order(make_boundary(geometry, predicates), value, predicates);
    if (result.valid) predicates.assign(value, representative);
    return result;
}

template <typename Predicates, typename Geometry>
inline geometry::order_selector calculate_point_order(Geometry const& geometry,
                                                      Predicates const& predicates)
{
    typename Predicates::template point_type<Geometry> representative;
    auto const result = calculate_point_order(geometry, representative, predicates);
    return !result.valid ? geometry::order_undetermined
        : result.clockwise ? geometry::clockwise : geometry::counterclockwise;
}

template <typename Predicates, typename Ring, typename Point>
inline bool first_boundary_point(Ring const& ring, Point& output, Predicates const& predicates, ring_tag)
{
    auto const first = boost::begin(ring);
    if (first == boost::end(ring)) return false;
    using point = typename Predicates::template point_type<Ring>;
    predicates.assign(predicates.template vertex<point>(first), output);
    return true;
}

template <typename Predicates, typename Box, typename Point>
inline bool first_boundary_point(Box const& box, Point& output, Predicates const& predicates, box_tag)
{
    predicates.assign(predicates.corner(box, 0), output);
    return true;
}

template <typename Predicates, typename Inner, typename Outer, typename Point>
inline int classify_selected(Inner const& inner, Outer const& outer, Point const& sample,
                             Predicates const& predicates)
{
    return boost::variant2::visit([&](auto const& a, auto const& b)
    {
        return classify(a, b, sample, predicates);
    }, inner, outer);
}

template <typename Predicates, typename A, typename B, typename P, typename Q>
inline bool equals(A const& a, B const& b, P const& a_sample, Q const& b_sample,
                   Predicates const& predicates)
{
    // Identical chains have the same least surviving vertex even with different splits.
    return predicates.equal(a_sample, b_sample)
        && classify_selected(a, b, a_sample, predicates) == 0
        && classify_selected(b, a, b_sample, predicates) == 0;
}

template <typename Predicates, typename Outer, typename Inner, typename P, typename Q>
inline bool properly_contains(Outer const& outer, Inner const& inner, P const& outer_sample,
                              Q const& inner_sample, Predicates const& predicates)
{
    return classify_selected(inner, outer, inner_sample, predicates) >= 0
        && classify_selected(outer, inner, outer_sample, predicates) < 0;
}

}}}}} // namespace boost::geometry::detail::overlay::ring_topology

#endif
