// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_OPERATION_GEOMETRY_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_OPERATION_GEOMETRY_HPP

#include <array>
#include <cstddef>
#include <deque>
#include <exception>
#include <iterator>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>
#include <vector>
#include <boost/assert.hpp>
#include <boost/core/ignore_unused.hpp>
#include <boost/mp11.hpp>
#include <boost/range.hpp>
#include <boost/variant2/variant.hpp>
#include <boost/geometry/core/geometry_types.hpp>
#include <boost/geometry/core/exterior_ring.hpp>
#include <boost/geometry/core/interior_rings.hpp>
#include <boost/geometry/core/point_order.hpp>
#include <boost/geometry/geometries/helper_geometry.hpp>
#include <boost/geometry/geometries/linestring.hpp>
#include <boost/geometry/geometries/polygon.hpp>
#include <boost/geometry/geometries/ring.hpp>
#include <boost/geometry/strategies/cartesian/exact/construction_rounding.hpp>
#include <boost/geometry/strategies/cartesian/exact/native_traits.hpp>
#include <boost/geometry/views/detail/indexed_point_view.hpp>
#include <boost/geometry/views/detail/iterator_point_view.hpp>

namespace boost { namespace geometry { namespace detail { namespace buffer
{
struct buffered_ring_collection_tag;
}}}}

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

template <typename OperationTypes> class point_ref;
template <typename OperationTypes> struct intersection_record;
template <typename OperationTypes> class geometry_context;
template <typename OperationTypes> class midpoint_query;

template <typename Point> struct point_operation { using type = void; };
template <typename Types> struct point_operation<point_ref<Types>> { using type = Types; };
template <typename Types> struct point_operation<midpoint_query<Types>> { using type = Types; };
template <typename Iterator> struct point_operation<geometry::detail::iterator_point_view<Iterator>>
    : point_operation<typename std::iterator_traits<Iterator>::value_type> {};
template <typename Point> using operation_types_of = point_operation<std::decay_t<Point>>;

// Indirect points must not go through BG coordinate access, which rounds them.
template <typename Point>
auto expanded_point_of(Point const& point)
{
    return expand_coordinates(geometry::get<0>(point), geometry::get<1>(point));
}

template <typename Types> auto expanded_point_of(point_ref<Types> const& point)
{ return point.expanded(); }
template <typename Types> auto expanded_point_of(midpoint_query<Types> const& point)
{ return point.expanded(); }

template <typename T> struct record_point : std::false_type {};
template <typename R> struct record_point<point_ref<R>> : std::true_type {};

struct original_edge
{
    std::size_t range = (std::numeric_limits<std::size_t>::max)();
    std::size_t segment = 0;
    bool valid() const { return range != (std::numeric_limits<std::size_t>::max)(); }
    bool operator==(original_edge const& other) const
    { return range == other.range && segment == other.segment; }
};

namespace source_geometry_detail
{
template <typename Polygon>
struct polygon_ranges
{
    using exterior = decltype(geometry::exterior_ring(std::declval<Polygon const&>()));
    using interiors = decltype(geometry::interior_rings(std::declval<Polygon const&>()));
    using interior = decltype(*boost::begin(std::declval<interiors&>()));
    using exterior_type = std::remove_cv_t<std::remove_reference_t<exterior>>;
    using interior_type = std::remove_cv_t<typename boost::range_value<std::remove_reference_t<interiors>>::type>;
    template <typename R> using iterator = typename boost::range_iterator<std::remove_reference_t<R> const>::type;
    static constexpr bool stable = std::is_lvalue_reference<exterior>::value
        && std::is_lvalue_reference<interiors>::value && std::is_lvalue_reference<interior>::value
        && std::is_same<iterator<exterior>, iterator<interior>>::value;
};

template <typename G, typename Tag = geometry::tag_t<G>>
struct geometries : std::false_type { using type = boost::mp11::mp_list<>; };

template <typename G>
struct single_geometry : std::true_type { using type = boost::mp11::mp_list<G>; };

template <typename G> struct geometries<G, point_tag> : single_geometry<G> {};
template <typename G> struct geometries<G, multi_point_tag> : single_geometry<G> {};
template <typename G> struct geometries<G, segment_tag> : single_geometry<G> {};
template <typename G> struct geometries<G, linestring_tag> : single_geometry<G> {};
template <typename G> struct geometries<G, ring_tag> : single_geometry<G> {};
template <typename G> struct geometries<G, box_tag> : single_geometry<G> {};

template <typename Sequence> struct geometry_sequence;
template <typename... G>
struct geometry_sequence<geometry::util::type_sequence<G...>>
    : boost::mp11::mp_all<geometries<G>...>
{ using type = boost::mp11::mp_append<typename geometries<G>::type...>; };

template <typename G> struct geometries<G, dynamic_geometry_tag>
    : geometry_sequence<typename geometry::traits::geometry_types<G>::type> {};
template <typename G> struct geometries<G, geometry_collection_tag>
    : geometries<G, dynamic_geometry_tag> {};
template <typename G> struct geometries<G, multi_polygon_tag>
    : geometries<typename boost::range_value<G>::type>
{
    using type = boost::mp11::mp_push_front<
        typename geometries<typename boost::range_value<G>::type>::type, G>;
};
template <typename G> struct geometries<G, multi_linestring_tag>
    : geometries<G, multi_polygon_tag> {};
template <typename G> struct geometries<G, geometry::detail::buffer::buffered_ring_collection_tag>
    : geometries<typename boost::range_value<G>::type> {};
template <typename G> struct geometries<G, polygon_tag> : std::true_type
{
    using ranges = polygon_ranges<G>;
    using type = boost::mp11::mp_list<G, typename ranges::exterior_type, typename ranges::interior_type>;
};

template <typename A, typename B>
using source_types = boost::mp11::mp_unique<boost::mp11::mp_append<
    typename geometries<A>::type, typename geometries<B>::type>>;

template <typename CoordinateType, typename G>
using native_source_coordinates = std::integral_constant<bool,
    geometry::dimension<G>::value == 2
    && std::is_same<geometry::coordinate_system_t<G>, cs::cartesian>::value
    && native_coordinate_supported<geometry::coordinate_type_t<G>>::value
    && lossless_coordinate_conversion<geometry::coordinate_type_t<G>, CoordinateType>>;

template <typename CoordinateType, typename G, typename Tag = geometry::tag_t<G>>
struct native_source : native_source_coordinates<CoordinateType, G> {};

template <typename CoordinateType, typename G>
struct native_source<CoordinateType, G, polygon_tag> : std::integral_constant<bool,
    native_source_coordinates<CoordinateType, G>::value && polygon_ranges<G>::stable>
{};

template <typename CoordinateType, typename A, typename B, bool = geometries<A>::value && geometries<B>::value>
struct native_sources : std::false_type {};

template <typename CoordinateType, typename A, typename B>
struct native_sources<CoordinateType, A, B, true>
    : boost::mp11::mp_all_of_q<source_types<A, B>, boost::mp11::mp_bind_front<native_source, CoordinateType>>
{};

template <typename G> using point_pointer = std::remove_pointer_t<geometry::point_type_t<G>> const*;
template <typename G> using geometry_pointer = G const*;
template <typename G> using is_circular = std::integral_constant<bool,
    std::is_same<geometry::tag_t<G>, ring_tag>::value
    || std::is_same<geometry::tag_t<G>, box_tag>::value>;
template <typename G> using is_boundary_range = std::integral_constant<bool,
    std::is_same<geometry::tag_t<G>, ring_tag>::value
    || std::is_same<geometry::tag_t<G>, linestring_tag>::value>;
template <typename G> using is_range = std::integral_constant<bool,
    is_boundary_range<G>::value || std::is_same<geometry::tag_t<G>, multi_point_tag>::value>;
template <typename G> using is_indexed = std::integral_constant<bool,
    std::is_same<geometry::tag_t<G>, box_tag>::value
    || std::is_same<geometry::tag_t<G>, segment_tag>::value>;
template <typename G> using is_boundary = std::integral_constant<bool,
    is_boundary_range<G>::value || is_indexed<G>::value>;
template <typename G> using iterator_access = geometry::detail::iterator_point_view<
    typename boost::range_iterator<G const>::type>;
template <typename G> using indexed_access = geometry::detail::indexed_point_view<G const,
    geometry::detail::runtime_point_index>;

template <typename G>
indexed_access<G> vertex(G const& source, std::size_t index, std::true_type)
{
    return {source, index};
}

template <typename G>
iterator_access<G> vertex(G const& source, std::size_t index, std::false_type)
{
    auto it = boost::begin(source);
    std::advance(it, index);
    return iterator_access<G>(it);
}

template <typename G>
std::size_t range_size(G const&, box_tag) { return 4; }
template <typename G>
std::size_t range_size(G const&, segment_tag) { return 2; }
template <typename G>
std::size_t range_size(G const& geometry, ring_tag)
{
    auto const size = boost::size(geometry);
    return size == 0 ? 0 : size - (geometry::closure<G>::value == closed ? 1 : 0);
}
template <typename G, typename Tag>
std::size_t range_size(G const& geometry, Tag) { return boost::size(geometry); }
template <typename G>
std::size_t range_size(G const& geometry) { return range_size(geometry, geometry::tag_t<G>{}); }

template <typename G>
std::size_t source_vertex_index(G const& geometry, std::size_t index, bool reverse)
{
    auto const size = range_size(geometry);
    BOOST_ASSERT(size != 0);
    if (is_circular<G>::value)
        return reverse ? (size - index % size) % size : index % size;
    else
    {
        BOOST_ASSERT(index < size);
        return reverse ? size - index - 1 : index;
    }
}

template <typename G>
std::size_t source_edge_index(G const& geometry, std::size_t index, bool reverse)
{
    if (!reverse) return index % range_size(geometry);
    return source_vertex_index(geometry, index + 1, true);
}
} // namespace source_geometry_detail

template <typename CoordinateType, typename G1, typename G2>
struct operation_types
{
    using coordinate_type = CoordinateType;
    using native_geometries = source_geometry_detail::source_types<G1, G2>;
    using native_ranges = boost::mp11::mp_copy_if<native_geometries, source_geometry_detail::is_range>;
    using native_boundaries = boost::mp11::mp_copy_if<native_geometries, source_geometry_detail::is_boundary>;
    using indexed_geometries = boost::mp11::mp_copy_if<native_geometries, source_geometry_detail::is_indexed>;
    using native_access = boost::mp11::mp_unique<boost::mp11::mp_append<
        boost::mp11::mp_transform<source_geometry_detail::point_pointer, native_geometries>,
        boost::mp11::mp_transform<source_geometry_detail::iterator_access, native_ranges>,
        boost::mp11::mp_transform<source_geometry_detail::indexed_access, indexed_geometries>>>;
    using point_type = point_ref<operation_types>;
};

template <typename OperationTypes>
struct intersection_record
{
    std::array<double, 2> approximate{};
    geometry_context<OperationTypes>* context = nullptr;
    // Resolved while the producing ranges are live, before turns can be
    // reordered or discarded. Both IDs refer to original input edges.
    std::array<original_edge, 2> supports;
    static constexpr std::size_t uncached = (std::numeric_limits<std::size_t>::max)();
    mutable std::size_t exact_index = uncached;
};

template <typename OperationTypes>
class point_ref
{
public:
    using operation_types = OperationTypes;
    using coordinate_type = typename OperationTypes::coordinate_type;
    using record_type = intersection_record<OperationTypes>;
    using variant_type = boost::mp11::mp_rename<boost::mp11::mp_append<typename OperationTypes::native_access,
        boost::mp11::mp_list<record_type*>>, boost::variant2::variant>;

    point_ref() = default;
    explicit point_ref(record_type& record) : m_value(&record) {}

    static point_ref borrow(point_ref const& source) { return source; }

    template <typename Source>
    static point_ref borrow(Source* source) { return borrow(*source); }

    template <typename Source>
    static point_ref borrow(Source const& source)
    {
        point_ref result;
        result.m_value = borrow_source(source,
            boost::mp11::mp_contains<typename OperationTypes::native_access, Source const*>{});
        return result;
    }

    template <typename Iterator>
    static point_ref borrow(geometry::detail::iterator_point_view<Iterator> const& view)
    {
        return borrow_iterator(view,
            boost::mp11::mp_contains<typename OperationTypes::native_access,
                                    geometry::detail::iterator_point_view<Iterator>>{});
    }

    template <typename Iterator>
    static point_ref from_iterator(Iterator const& iterator)
    {
        return borrow(geometry::detail::iterator_point_view<Iterator>(iterator));
    }

    template <bool Reverse, typename Range, typename Identifier>
    static void copy_source_vertex(Range const& range, Identifier const& id,
                                   decltype(id.segment_index) offset, point_ref& output)
    {
        auto index = id.segment_index + offset;
        if (source_geometry_detail::is_circular<Range>::value)
        {
            auto const size = static_cast<decltype(index)>(source_geometry_detail::range_size(range));
            index %= size;
            if (index < 0) index += size;
        }
        output = geometry_context<OperationTypes>::native_vertex(range,
            source_geometry_detail::source_vertex_index(range, std::size_t(index), Reverse));
    }

    bool is_native() const { return !boost::variant2::holds_alternative<record_type*>(m_value); }
    record_type& record() const
    {
        auto const value = boost::variant2::get_if<record_type*>(&m_value);
        BOOST_ASSERT(value && *value);
        return **value;
    }

    template <typename Apply>
    decltype(auto) visit(Apply&& apply) const
    {
        return boost::variant2::visit([&](auto const& value) -> decltype(auto)
        {
            return visit_value(value, apply);
        }, m_value);
    }

    coordinate_type native_coordinate(std::size_t dimension) const
    {
        BOOST_ASSERT(is_native());
        return boost::variant2::visit([&](auto const& value) -> coordinate_type
        {
            return native_coordinate(value, dimension);
        }, m_value);
    }

    bool native_coordinate(std::size_t dimension, coordinate_type& output) const
    {
        BOOST_ASSERT(dimension < 2);
        if (is_native()) { output = native_coordinate(dimension); return true; }
        auto const& source = record();
        for (auto const& support : source.supports)
        {
            auto const edge = source.context->support_coordinates(support);
            if (edge[dimension] == edge[dimension + 2])
            { output = edge[dimension]; return true; }
        }
        return false;
    }

    scalar_approximation approximation(std::size_t dimension) const
    {
        BOOST_ASSERT(dimension < 2);
        if (!is_native())
            return construction_rounding::enclose(
                record().approximate[dimension]);
        return forward_error::native_approximation(native_coordinate(dimension));
    }

    std::array<coordinate_type, 8> producers() const;
    using exact_point = expanded_intersection_for<coordinate_type>;
    exact_point expanded() const;

    template <typename Output>
    Output emit(std::size_t dimension) const
    {
        static_assert(native_coordinate_supported<Output>::value, "Exact Cartesian output requires native coordinates");
        if (is_native()) return geometry::util::numeric_cast<Output>(native_coordinate(dimension));
        return emit_constructed<Output>(dimension, std::is_same<Output, float>{});
    }

private:
    template <typename Output>
    Output emit_constructed(std::size_t dimension, std::false_type) const
    {
        BOOST_ASSERT(dimension < 2);
        return geometry::util::numeric_cast<Output>(record().approximate[dimension]);
    }

    template <typename Output>
    Output emit_constructed(std::size_t dimension, std::true_type) const
    {
        // Round the exact quotient directly in the output type to avoid double rounding.
        Output rounded{};
        auto const p = expanded();
        if (!construction_rounding::detail::try_round_quotient(
                dimension == 0 ? p.x : p.y, p.w, rounded))
            throw std::domain_error("Intersection has no finite float approximation");
        return rounded;
    }

    template <typename Source>
    static Source const* borrow_source(Source const& source, std::true_type) { return &source; }

    template <typename Source>
    static Source const& borrow_source(Source const& source, std::false_type)
    {
        static_assert(boost::mp11::mp_contains<typename OperationTypes::native_access, Source>::value,
            "Borrow an original input accessor, not a temporary coordinate snapshot");
        return source;
    }

    template <typename View>
    static point_ref borrow_iterator(View const& view, std::true_type)
    {
        point_ref result;
        result.m_value = view;
        return result;
    }

    template <typename View>
    static point_ref borrow_iterator(View const& view, std::false_type)
    {
        // An unregistered view may be discarded only if it refers to a stable
        // vertex or reads an implicit handle we can copy.
        using reference = typename View::reference;
        static_assert(std::is_lvalue_reference<reference>::value
            || std::is_same<std::decay_t<reference>, point_ref>::value,
            "Value-producing iterators must be registered with the operation");
        return borrow(view.read());
    }

    template <typename Apply>
    decltype(auto) visit_value(record_type*, Apply& apply) const { return apply(*this); }

    template <typename P, typename Apply>
    static decltype(auto) visit_value(P const* point, Apply& apply)
    {
        BOOST_ASSERT(point);
        return apply(*point);
    }

    template <typename Accessor, typename Apply>
    static decltype(auto) visit_value(Accessor const& accessor, Apply& apply) { return apply(accessor); }

    static coordinate_type native_coordinate(record_type*, std::size_t) { std::terminate(); }

    template <typename Accessor>
    static coordinate_type native_coordinate(Accessor const& value, std::size_t dimension)
    {
        return dimension == 0 ? geometry::get<0>(value) : geometry::get<1>(value);
    }

    variant_type m_value;
};

}}}}}

namespace boost { namespace geometry { namespace traits
{
template <typename R> struct tag<strategies::detail::exact_cartesian::point_ref<R>>
{ using type = point_tag; };
template <typename R> struct coordinate_type<strategies::detail::exact_cartesian::point_ref<R>>
{ using type = typename strategies::detail::exact_cartesian::point_ref<R>::coordinate_type; };
template <typename R> struct coordinate_system<strategies::detail::exact_cartesian::point_ref<R>>
{ using type = cs::cartesian; };
template <typename R> struct dimension<strategies::detail::exact_cartesian::point_ref<R>>
    : std::integral_constant<std::size_t, 2> {};
template <typename R, std::size_t D>
struct access<strategies::detail::exact_cartesian::point_ref<R>, D>
{
    using point = strategies::detail::exact_cartesian::point_ref<R>;
    static auto get(point const& p)
    {
        // An implicit point can only be read by the exact kernel or emitted.
        BOOST_ASSERT_MSG(p.is_native(), "Implicit geometry points require a strategy predicate");
        return p.native_coordinate(D);
    }
    static void set(point&, typename point::coordinate_type const&)
    { BOOST_ASSERT_MSG(false, "Implicit geometry points are assigned as a whole"); std::terminate(); }
};

}}}

namespace boost { namespace geometry { namespace detail_dispatch
{
template <typename OperationTypes, typename Units>
struct helper_geometry<strategies::detail::exact_cartesian::point_ref<OperationTypes>,
    typename strategies::detail::exact_cartesian::point_ref<OperationTypes>::coordinate_type, Units, point_tag>
{
    using type = strategies::detail::exact_cartesian::point_ref<OperationTypes>;
};
}}}

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

// Geometry storage, not a numerical producer pool. Labels describe the edge
// arriving at each vertex. The first vertex's label is unused in an open path.
template <typename Point, typename Allocator>
class supported_vector : public std::vector<Point, Allocator>
{
    using base = std::vector<Point, Allocator>;
public:
    using typename base::iterator;
    original_edge pending;
    std::vector<original_edge> incoming;

    struct tail_edge
    {
        original_edge support;
        tail_edge(supported_vector const& range, std::size_t index) : support(range.incoming[index]) {}
        void restore(supported_vector& range) const { range.incoming.back() = support; }
    };

    struct closing_edge
    {
        original_edge support;
        explicit closing_edge(supported_vector const& range) : support(range.incoming.back()) {}
        static void erase_first(supported_vector& range) { range.erase(range.begin()); }
        void restore(supported_vector& range, bool reclosed) const
        {
            if (!range.empty()) range.incoming.front() = support;
            if (reclosed) range.pending = range.incoming.back() = support;
        }
    };

    void push_back(Point const& point) { base::push_back(point); incoming.push_back(pending); }
    void push_back(Point&& point) { base::push_back(std::move(point)); incoming.push_back(pending); }
    void pop_back() { base::pop_back(); incoming.pop_back(); }
    void clear() { base::clear(); incoming.clear(); pending = {}; }
    void resize(std::size_t size) { base::resize(size); incoming.resize(size); }
    iterator erase(iterator first, iterator last)
    {
        auto const a = first - base::begin(), b = last - base::begin();
        incoming.erase(incoming.begin() + a, incoming.begin() + b);
        return base::erase(first, last);
    }
    iterator erase(iterator position) { return erase(position, position + 1); }
};

template <typename Range>
struct has_supports : std::false_type {};

template <typename Point, template <typename> class Allocator>
struct has_supports<model::linestring<Point, supported_vector, Allocator>> : std::true_type {};

template <typename Point, bool CW, bool Closed, template <typename> class Allocator>
struct has_supports<model::ring<Point, CW, Closed, supported_vector, Allocator>> : std::true_type {};

template <typename OperationTypes>
struct working_geometry_models
{
    using point = point_ref<OperationTypes>;
    using line = model::linestring<point, supported_vector>;
    template <bool CW, bool Closed> using ring = model::ring<point, CW, Closed, supported_vector>;
    template <bool CW, bool Closed> using polygon = model::polygon<point, CW, Closed, supported_vector>;
};

template <typename OperationTypes>
class geometry_context
{
    using range_variant = boost::mp11::mp_rename<boost::mp11::mp_push_front<boost::mp11::mp_transform<
        source_geometry_detail::geometry_pointer, typename OperationTypes::native_boundaries>,
        boost::variant2::monostate>, boost::variant2::variant>;
    using support_type = std::array<typename OperationTypes::coordinate_type, 4>;

    static support_type support_coordinates(boost::variant2::monostate, std::size_t)
    {
        std::terminate();
    }

    template <typename G>
    static support_type support_coordinates(G const* range, std::size_t segment)
    {
        using indexed = source_geometry_detail::is_indexed<G>;
        auto next = segment + 1;
        if (source_geometry_detail::is_circular<G>::value
            && next == source_geometry_detail::range_size(*range))
            next = 0;
        auto const first = source_geometry_detail::vertex(*range, segment, indexed{});
        auto const second = source_geometry_detail::vertex(*range, next, indexed{});
        using c = typename support_type::value_type;
        return {{c(geometry::get<0>(first)), c(geometry::get<1>(first)),
                 c(geometry::get<0>(second)), c(geometry::get<1>(second))}};
    }
    std::vector<range_variant> m_ranges;
    // Appending a record does not invalidate point references in turns or output.
    using intersection_storage = std::deque<intersection_record<OperationTypes>>;
    std::unique_ptr<intersection_storage> m_intersections;
    using coordinate = typename OperationTypes::coordinate_type;
    using exact_type = expanded_intersection_for<coordinate>;
    std::vector<exact_type> m_exact_intersections;

public:
    geometry_context() = default;
    geometry_context(geometry_context const&) = delete;
    geometry_context& operator=(geometry_context const&) = delete;

    // Consume the reference before another lookup can grow the vector.
    exact_type const& exact_intersection(point_ref<OperationTypes> const& point)
    {
        auto const& record = point.record();
        if (record.exact_index == intersection_record<OperationTypes>::uncached)
        {
            m_exact_intersections.push_back(expand_intersection(point.producers()));
            record.exact_index = m_exact_intersections.size() - 1;
        }
        return m_exact_intersections[record.exact_index];
    }

    point_ref<OperationTypes> construct_intersection(original_edge first, original_edge second)
    {
        if (!m_intersections) m_intersections = std::make_unique<intersection_storage>();
        m_intersections->emplace_back();
        auto& record = m_intersections->back();
        record.context = this;
        record.supports = {{first, second}};
        point_ref<OperationTypes> const point(record);
        record.approximate = construction_rounding::intersection_approximation(
            point.producers());
        return point;
    }

    template <typename Range>
    std::size_t register_range(Range const& range)
    {
        for (std::size_t i = 0; i != m_ranges.size(); ++i)
            if (auto ptr = boost::variant2::get_if<Range const*>(&m_ranges[i]))
                if (*ptr == &range) return i;
        m_ranges.emplace_back(&range);
        return m_ranges.size() - 1;
    }

    template <typename G>
    static point_ref<OperationTypes> native_vertex(G const& range, std::size_t index)
    {
        return point_ref<OperationTypes>::borrow(source_geometry_detail::vertex(
            range, index, source_geometry_detail::is_indexed<G>{}));
    }

    support_type support_coordinates(original_edge const& edge) const
    {
        BOOST_ASSERT(edge.valid() && edge.range < m_ranges.size());
        return boost::variant2::visit([&](auto const& source)
        {
            return support_coordinates(source, edge.segment);
        }, m_ranges[edge.range]);
    }
};


template <typename OperationTypes>
std::array<typename point_ref<OperationTypes>::coordinate_type, 8> point_ref<OperationTypes>::producers() const
{
    auto const& value = record();
    BOOST_ASSERT(value.context);
    auto const a = value.context->support_coordinates(value.supports[0]);
    auto const b = value.context->support_coordinates(value.supports[1]);
    return {{a[0], a[1], a[2], a[3], b[0], b[1], b[2], b[3]}};
}

template <typename OperationTypes>
typename point_ref<OperationTypes>::exact_point point_ref<OperationTypes>::expanded() const
{
    if (is_native())
    {
        exact_point result;
        copy_expanded_point(result, expand_coordinates(native_coordinate(0), native_coordinate(1)));
        return result;
    }
    return record().context->exact_intersection(*this);
}

}}}}}

#endif
