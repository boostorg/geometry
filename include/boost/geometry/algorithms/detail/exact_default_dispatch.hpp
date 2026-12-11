// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_EXACT_DEFAULT_DISPATCH_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_EXACT_DEFAULT_DISPATCH_HPP

#include <type_traits>
#include <boost/range/iterator.hpp>
#include <boost/range/value_type.hpp>
#include <boost/type_traits/make_void.hpp>
#include <boost/geometry/strategies/detail/cartesian_exact_default.hpp>

namespace boost { namespace geometry { namespace detail { namespace cartesian_exact_default
{

enum class family { unsupported, point, line, area, segment, box };
enum class operation { intersection, difference, union_, sym_difference };

template <typename G>
constexpr family kind()
{
    using tag = tag_t<G>;
    return std::is_same<tag, point_tag>::value || std::is_same<tag, multi_point_tag>::value ? family::point
         : std::is_same<tag, linestring_tag>::value || std::is_same<tag, multi_linestring_tag>::value ? family::line
         : std::is_same<tag, ring_tag>::value || std::is_same<tag, polygon_tag>::value
             || std::is_same<tag, multi_polygon_tag>::value ? family::area
         : std::is_same<tag, segment_tag>::value ? family::segment
         : std::is_same<tag, box_tag>::value ? family::box
         : family::unsupported;
}

template <typename Out, typename = void> struct element { using type = void; };
template <typename Out>
struct element<Out, boost::void_t<typename boost::range_iterator<Out>::type>>
{
    using type = typename boost::range_value<Out>::type;
};

template <typename A, typename B>
constexpr bool relation = pair<A, B>::value && (
    (kind<A>() <= family::area && kind<B>() <= family::area)
    || (kind<A>() == family::box && kind<B>() == family::area));

template <typename Out, bool = native<Out>::value>
struct floating_output : std::false_type {};

template <typename Out>
struct floating_output<Out, true>
    : std::is_floating_point<coordinate_type_t<Out>> {};

template <operation Op, typename A, typename B, typename Out>
constexpr bool set_operation()
{
    using output = typename element<Out>::type;
    constexpr auto a = kind<A>(), b = kind<B>(), o = kind<output>();
    return pair<A, B>::value && (
        (Op == operation::intersection && a == family::box && b == family::box
            && kind<Out>() == family::box && floating_output<Out>::value)
        || (floating_output<output>::value && (
            a == family::box || b == family::box
                ? Op == operation::intersection && (
                    (o == family::line
                        && (a == family::line || b == family::line || a == family::segment || b == family::segment))
                    || (o == family::area && (a == family::area || b == family::area)))
            : a == family::segment || b == family::segment
                ? Op == operation::intersection && a == b && o == family::point
            : Op == operation::intersection ? (o == (a < b ? a : b) || o == family::point)
            : Op == operation::difference ? a <= b && o == a
            : a == b && o == a)));
}

}}}} // namespace boost::geometry::detail::cartesian_exact_default

#endif
