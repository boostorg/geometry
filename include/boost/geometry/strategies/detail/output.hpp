// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_OUTPUT_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_OUTPUT_HPP

#include <cstddef>
#include <utility>
#include <boost/range/value_type.hpp>
#include <boost/geometry/core/mutable_range.hpp>
#include <boost/geometry/util/tuples.hpp>
#include <boost/geometry/util/type_traits.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Src, typename Dst, typename Convert>
void append_converted_output(Src const& src, Dst& dst, Convert const& convert);

template <typename Src, typename Dst, typename Convert, std::size_t... I>
void append_converted_output(Src const& src, Dst& dst, Convert const& convert, std::index_sequence<I...>)
{ (append_converted_output(tuples::get<I>(src), tuples::get<I>(dst), convert), ...); }

template <typename Src, typename Dst, typename Convert>
void append_converted_output(Src const& src, Dst& dst, Convert const& convert)
{
    if constexpr (tuples::is_tuple<Dst>::value)
        append_converted_output(src, dst, convert, std::make_index_sequence<tuples::size<Dst>::value>());
    else if constexpr (util::is_box<Dst>::value)
        convert(src, dst, dst);
    else
        for (auto const& value : src)
        {
            typename boost::range_value<Dst>::type converted;
            convert(value, converted, dst);
            traits::push_back<Dst>::apply(dst, std::move(converted));
        }
}

struct identity_output
{
    template <typename Out> using working_type = Out;

    template <typename Out>
    static void append(Out const& working, Out& out)
    {
        append_converted_output(working, out,
            [](auto const& source, auto& destination, auto const&) { destination = source; });
    }
};

}}}} // namespace boost::geometry::strategies::detail

#endif
