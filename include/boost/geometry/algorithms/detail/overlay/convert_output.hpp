// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CONVERT_OUTPUT_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CONVERT_OUTPUT_HPP

#include <cstddef>
#include <type_traits>
#include <utility>
#include <boost/range/begin.hpp>
#include <boost/range/end.hpp>
#include <boost/range/value_type.hpp>
#include <boost/geometry/algorithms/convert.hpp>
#include <boost/geometry/algorithms/detail/visit.hpp>
#include <boost/geometry/core/tag_cast.hpp>
#include <boost/geometry/strategies/detail.hpp>
#include <boost/geometry/util/tuples.hpp>
#include <boost/geometry/util/type_traits.hpp>

#ifndef DOXYGEN_NO_DETAIL
namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Input, typename Output>
inline void umbrella_strategy::convert_output(Input const& input, Output& output)
{
    geometry::convert(input, output);
}

}}}} // namespace boost::geometry::strategies::detail

namespace boost { namespace geometry { namespace detail { namespace conversion
{

// The driver chooses what to copy. The access policy preserves the coordinate
// and source-edge representations of individual vertices.
template <typename Access>
class output_converter
{
    Access const& m_access;

    template <typename G>
    struct matching_tag
    {
        template <typename Candidate>
        using apply = std::is_same<geometry::tag_t<G>, geometry::tag_t<Candidate>>;
    };

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, point_tag) const
    { m_access.point_output(source, target); }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, linestring_tag) const
    {
        range_to_range::apply_with(source, target, m_access.range_appender(source, target));
    }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, ring_tag tag) const
    { ring_output(source, target, tag, geometry::tag_t<Target>{}); }

    template <typename Source, typename Target>
    void ring_output(Source const& source, Target& target, ring_tag, ring_tag) const
    {
        range_to_range::apply_with(source, target, m_access.range_appender(source, target));
    }

    template <typename Source, typename Target, typename SourceTag>
    void ring_output(Source const& source, Target& target, SourceTag, polygon_tag) const
    {
        traits::clear<Target>::apply(target);
        apply(source, geometry::exterior_ring(target));
    }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, box_tag tag) const
    { ring_output(source, target, tag, geometry::tag_t<Target>{}); }

    template <typename Source, typename Target>
    void ring_output(Source const& source, Target& target, box_tag, ring_tag) const
    { m_access.box_to_ring(source, target); }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, polygon_tag) const
    {
        traits::clear<Target>::apply(target);
        geometry::detail::conversion::polygon_to_polygon<Source, Target>::apply(source, target,
            [&](auto const& from, auto& to) { apply(from, to); });
    }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, multi_tag) const
    {
        traits::clear<Target>::apply(target);
        append(source, target);
    }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, multi_point_tag) const
    {
        traits::clear<Target>::apply(target);
        for (auto it = boost::begin(source); it != boost::end(source); ++it)
            m_access.append_point(it, target);
    }

    template <typename Source, typename Target>
    void dispatch(Source const& source, Target& target, dynamic_geometry_tag) const
    {
        traits::visit<Source>::apply([&](auto const& geometry)
        {
            using selected = typename util::sequence_find_if<
                typename traits::geometry_types<Target>::type,
                matching_tag<std::decay_t<decltype(geometry)>>::template apply>::type;
            static_assert(!std::is_void<selected>::value, "Missing output collection member type");
            selected converted;
            apply(geometry, converted);
            target = std::move(converted);
        }, source);
    }

    template <typename Source, typename Target, std::size_t... I>
    void append_tuple(Source const& source, Target& target, std::index_sequence<I...>) const
    {
        int const unused[] = {0, (append_output(tuples::get<I>(source), tuples::get<I>(target)), 0)...};
        (void)unused;
    }

public:
    explicit output_converter(Access const& access) : m_access(access) {}

    template <typename Source, typename Target>
    void apply(Source const& source, Target& target) const
    {
        using tag = geometry::tag_cast_t<geometry::tag_t<Source>, multi_point_tag, multi_tag>;
        dispatch(source, target, tag{});
    }

    template <typename Source, typename Target>
    void append(Source const& source, Target& target) const
    {
        for (auto const& value : source)
        {
            typename boost::range_value<Target>::type converted;
            apply(value, converted);
            traits::push_back<Target>::apply(target, std::move(converted));
        }
    }

    template <typename Source, typename Target>
    std::enable_if_t<tuples::is_tuple<Target>::value>
    append_output(Source const& source, Target& target) const
    { append_tuple(source, target, std::make_index_sequence<tuples::size<Target>::value>{}); }

    template <typename Source, typename Target>
    std::enable_if_t<!tuples::is_tuple<Target>::value>
    append_output(Source const& source, Target& target) const
    { append(source, target); }
};

template <typename Source, typename Target, typename Strategy>
inline auto convert_output(Source const& source, Target& target, Strategy const& strategy, int)
    -> decltype(strategy.output(), void())
{
    auto const access = strategy.output();
    output_converter<std::decay_t<decltype(access)>>(access).apply(source, target);
}

template <typename Source, typename Target, typename Strategy>
inline void convert_output(Source const& source, Target& target, Strategy const& strategy, long)
{
    strategy.convert_output(source, target);
}

template <typename Source, typename Target, typename Strategy>
inline void convert_output(Source const& source, Target& target, Strategy const& strategy)
{
    convert_output(source, target, strategy, 0);
}

}}}} // namespace boost::geometry::detail::conversion
#endif

#endif
