// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_CARTESIAN_EXACT_DEFAULT_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_CARTESIAN_EXACT_DEFAULT_HPP

#include <cfloat>
#include <type_traits>
#include <boost/config.hpp>
#include <boost/type_traits/conjunction.hpp>
#include <boost/geometry/core/tag.hpp>
#include <boost/geometry/strategies/relate/services.hpp>

#if !defined(BOOST_NO_EXCEPTIONS) && !defined(__FAST_MATH__) && !defined(_M_FP_FAST) \
    && !(defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0) \
    && defined(FLT_EVAL_METHOD) && FLT_EVAL_METHOD == 0 && FLT_RADIX == 2 \
    && DBL_MANT_DIG == 53 && DBL_MIN_EXP == -1021 && DBL_MAX_EXP == 1024
#define BOOST_GEOMETRY_DETAIL_HAS_CARTESIAN_EXACT_DEFAULT

#include <boost/geometry/strategies/relate/cartesian_exact.hpp>
#endif

namespace boost { namespace geometry { namespace detail { namespace cartesian_exact_default
{

template <typename G, typename = void>
struct native : std::false_type {};

template <typename A, typename B, typename = void>
struct pair : std::false_type {};

template <typename G, typename Stock, typename Cartesian, typename = void>
struct native_predicate_strategy { using type = Stock; };

#ifdef BOOST_GEOMETRY_DETAIL_HAS_CARTESIAN_EXACT_DEFAULT
namespace kernel = strategies::detail::exact_cartesian;

template <typename G>
struct native<G, std::enable_if_t<boost::conjunction<
    std::integral_constant<bool, !std::is_pointer<G>::value
        && !std::is_same<tag_t<G>, dynamic_geometry_tag>::value
        && !std::is_same<tag_t<G>, geometry_collection_tag>::value
        && !std::is_same<tag_t<G>, geometry::detail::buffer::buffered_ring_collection_tag>::value>,
    kernel::source_geometry_detail::geometries<G>>::value>>
    : std::integral_constant<bool,
          kernel::binary64_supported<G>
          && dimension<G>::value == 2
          && std::is_same<coordinate_system_t<G>, cs::cartesian>::value
          && kernel::native_coordinate_supported<coordinate_type_t<G>>::value
          && !std::is_same<coordinate_type_t<G>, bool>::value
          && (!std::is_same<coordinate_type_t<G>, float>::value
              || (std::numeric_limits<float>::is_iec559 && sizeof(float) == 4 && FLT_MANT_DIG == 24))>
{};

template <typename G, typename Stock, typename Cartesian>
struct native_predicate_strategy<G, Stock, Cartesian,
    std::enable_if_t<native<G>::value && std::is_same<Stock, Cartesian>::value>>
{
    using type = strategies::relate::cartesian_exact<coordinate_type_t<G>>;
};

template <typename A, typename B, typename C>
constexpr bool lossless = kernel::lossless_coordinate_conversion<coordinate_type_t<A>, C>
                       && kernel::lossless_coordinate_conversion<coordinate_type_t<B>, C>;

template <typename A, typename B>
using common = std::common_type_t<coordinate_type_t<A>, coordinate_type_t<B>>;

template <typename A, typename B>
using coordinate = std::conditional_t<lossless<A, B, common<A, B>>, common<A, B>, double>;

template <typename A, typename B>
struct pair<A, B, std::enable_if_t<native<A>::value && native<B>::value>>
    : std::integral_constant<bool,
          kernel::source_geometry_detail::native_sources<coordinate<A, B>, A, B>::value
          && std::is_same<typename strategies::relate::services::default_strategy<A, B>::type,
                          strategies::relate::cartesian<>>::value>
{
    using strategy = strategies::relate::cartesian_exact<coordinate<A, B>>;
};

#endif

template <bool Exact, typename A, typename B>
struct select : strategies::relate::services::default_strategy<A, B> {};

template <typename A, typename B>
struct select<true, A, B> { using type = typename pair<A, B>::strategy; };

template <bool Exact, typename A, typename B>
using strategy_t = typename select<Exact, A, B>::type;

}}}} // namespace boost::geometry::detail::cartesian_exact_default

#endif
