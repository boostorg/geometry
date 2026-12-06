// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_GEOMETRY_CONVERSION_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_GEOMETRY_CONVERSION_HPP

#include <tuple>
#include <type_traits>
#include <vector>
#include <utility>

#include <boost/geometry/util/type_traits.hpp>
#include <boost/geometry/geometries/adapted/boost_variant.hpp>
#include <boost/geometry/geometries/geometry_collection.hpp>
#include <boost/geometry/geometries/multi_linestring.hpp>
#include <boost/geometry/geometries/multi_point.hpp>
#include <boost/geometry/geometries/multi_polygon.hpp>
#include <boost/geometry/util/tuples.hpp>
#include <boost/assert.hpp>
#include <boost/geometry/strategies/cartesian/exact/implicit_segment_intersection.hpp>
#include <boost/geometry/util/convert_point_to_point.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

// Closed means an explicit duplicate endpoint. Slot zero then aliases the
// closing edge stored at the last vertex; otherwise slot zero is unused.
// Pending describes caller-selected continuation and is not changed here.
template <bool Closed, typename Range>
void reverse_supported(Range& range)
{
    BOOST_ASSERT(range.incoming.size() == range.size());
    if (range.size() < 2)
    {
        return;
    }
    std::reverse(range.begin(), range.end());
    std::reverse(range.incoming.begin() + 1, range.incoming.end());
    if (Closed)
    {
        range.incoming.front() = range.incoming.back();
    }
}

template <typename Types, typename G, typename Tag = geometry::tag_t<G>>
struct rebind_working { using type = G; };

template <typename Types, typename G> struct rebind_working<Types, G, point_tag>
{ using type = point_ref<Types>; };
template <typename Types, typename G> struct rebind_working<Types, G, linestring_tag>
{ using type = typename working_geometry_models<Types>::line; };
template <typename Types, typename Box>
struct rebind_working<Types, Box, box_tag>
{
    static_assert(!std::is_same<Box, Box>::value, "Exact working boxes must retain their native type");
};
template <typename Types, typename G> struct rebind_working<Types, G, ring_tag>
{ using type = typename working_geometry_models<Types>::template ring<geometry::point_order<G>::value == clockwise,
                                        geometry::closure<G>::value == closed>; };
template <typename Types, typename G> struct rebind_working<Types, G, polygon_tag>
{ using type = typename working_geometry_models<Types>::template polygon<geometry::point_order<G>::value == clockwise,
                                            geometry::closure<G>::value == closed>; };
template <typename Types, typename G> struct rebind_working<Types, G, multi_point_tag>
{ using type = model::multi_point<point_ref<Types>>; };
template <typename Types, typename G> struct rebind_working<Types, G, multi_linestring_tag>
{ using type = model::multi_linestring<typename working_geometry_models<Types>::line>; };
template <typename Types, typename G> struct rebind_working<Types, G, multi_polygon_tag>
{ using type = model::multi_polygon<typename rebind_working<Types, typename boost::range_value<G>::type>::type>; };

template <typename Types, typename Sequence> struct rebind_working_variant;
template <typename Types, typename... G>
struct rebind_working_variant<Types, util::type_sequence<G...>>
{
    using members = boost::mp11::mp_unique<boost::mp11::mp_list<typename rebind_working<Types, G>::type...>>;
    using type = boost::mp11::mp_rename<members, boost::variant>;
};

template <typename Types, typename G> struct rebind_working<Types, G, dynamic_geometry_tag>
    : rebind_working_variant<Types, typename traits::geometry_types<G>::type> {};

template <typename Types, typename G> struct rebind_working<Types, G, geometry_collection_tag>
{
    using type = model::geometry_collection<typename rebind_working_variant<
        Types, typename traits::geometry_types<G>::type>::type>;
};

template <typename Types, typename G> struct rebind_working<Types, G, void>
{ using type = std::vector<typename rebind_working<Types, typename boost::range_value<G>::type>::type>; };
template <typename Types, typename G, bool IsTuple = tuples::is_tuple<G>::value>
struct rebind_output_tuple : rebind_working<Types, G> {};

template <typename Types, typename G>
struct rebind_output_tuple<Types, G, true>
{
    template <std::size_t... I>
    static auto type_of(std::index_sequence<I...>)
        -> std::tuple<typename rebind_output_tuple<Types, typename tuples::element<I, G>::type>::type...>;
    using type = decltype(type_of(std::make_index_sequence<tuples::size<G>::value>()));
};

template <typename Types, typename Geometry, bool IsBox = util::is_box<Geometry>::value>
struct working_output : rebind_output_tuple<Types, Geometry> {};

template <typename Types, typename Geometry>
struct working_output<Types, Geometry, true> { using type = Geometry; };

template <typename Types>
class output_access
{
    using point = point_ref<Types>;
    geometry_context<Types>& m_context;

public:
    template <typename Out> using working_type = typename working_output<Types, Out>::type;

    explicit output_access(geometry_context<Types>& context) : m_context(context) {}

    template <typename Source>
    static void point_output(Source const& source, point& target)
    {
        target = point::borrow(source);
    }

    static void point_output(point const& source, point& target)
    {
        target = source;
    }

    template <typename Target>
    static void point_output(point const& source, Target& target)
    {
        using C = geometry::coordinate_type_t<Target>;
        geometry::set<0>(target, source.template emit<C>(0));
        geometry::set<1>(target, source.template emit<C>(1));
    }

    template <typename Source, typename Target>
    auto range_appender(Source const& source, Target& target) const
    {
        return range_appender(source, target, has_supports<Target>{});
    }

private:
    template <typename Source, typename Target>
    auto range_appender(Source const& source, Target& target, std::true_type) const
    {
        auto const& original = implicit_segment_detail::source_range(source);
        auto const size = source_geometry_detail::range_size(original);
        using range = std::decay_t<decltype(original)>;
        using supports = has_supports<range>;
        return [this, &original, &target, size](auto const&, std::size_t offset)
        {
            constexpr bool circular = source_geometry_detail::is_circular<range>::value;
            constexpr bool is_ring = util::is_ring<Source>::value;
            constexpr bool reverse = geometry::point_order<Source>::value != geometry::point_order<Target>::value;
            // The view closes before reversing. A reversed closed view starts
            // at the same vertex, then visits the last distinct vertex.
            auto const index = circular ? (reverse ? (size - offset) % size : offset % size)
                                        : reverse ? size - offset - 1 : offset;
            auto const segment = reverse ? index : index == 0 ? size - 1 : index - 1;
            target.pending = is_ring || offset != 0
                ? implicit_segment_detail::support(m_context, original, segment, supports{})
                : original_edge{};
            target.push_back(implicit_segment_detail::vertex<Types>(original, index, supports{}));
        };
    }

    template <typename Source, typename Target>
    static auto range_appender(Source const&, Target& target, std::false_type)
    {
        return [&](auto const& it, std::size_t) { append_point(it, target); };
    }

public:
    template <typename Iterator, typename Target>
    static void append_point(Iterator const& it, Target& target)
    {
        typename boost::range_value<Target>::type converted;
        point_output(*it, converted);
        traits::push_back<Target>::apply(target, std::move(converted));
    }

    template <typename Source, typename Target>
    void box_to_ring(Source const& source, Target& target) const
    {
        traits::clear<Target>::apply(target);
        auto const range = m_context.register_range(source);
        constexpr bool reverse = geometry::point_order<Target>::value != clockwise;
        auto const size = source_geometry_detail::range_size(source);
        auto const count = size + (geometry::closure<Target>::value == closed);
        for (std::size_t i = 0; i != count; ++i)
        {
            auto const edge = i == 0 ? size - 1 : i - 1;
            target.pending = {range, source_geometry_detail::source_edge_index(source, edge, reverse)};
            target.push_back(m_context.native_vertex(source,
                source_geometry_detail::source_vertex_index(source, i, reverse)));
        }
    }
};

}}}}}

namespace boost { namespace geometry { namespace detail { namespace conversion
{
template <typename Source, typename Types>
struct point_to_point<Source, strategies::detail::exact_cartesian::point_ref<Types>, 0, 2>
{
    using point = strategies::detail::exact_cartesian::point_ref<Types>;

    static void apply(Source const& source, point& target)
    {
        target = point::borrow(source);
    }
};
}}}}

#endif
