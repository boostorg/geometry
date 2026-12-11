// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_RELATE_DEFAULT_PREDICATE_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_RELATE_DEFAULT_PREDICATE_HPP

#include <boost/range/iterator_range_core.hpp>
#include <boost/geometry/algorithms/detail/exact_default_dispatch.hpp>
#include <boost/geometry/algorithms/detail/for_each_range.hpp>
#include <boost/geometry/algorithms/detail/relate/relate_impl.hpp>
#include <boost/geometry/algorithms/envelope.hpp>
#include <boost/geometry/algorithms/is_empty.hpp>

namespace boost { namespace geometry { namespace detail { namespace relate
{

template <typename A, typename B, typename Strategy>
bool equality_can_match(A const& a, B const& b, Strategy const& strategy, std::true_type)
{
    typename Strategy::equality_box_type bounds;
    geometry::envelope(a, bounds, strategies::relate::cartesian<>{});
    unsigned reached = 0;
    bool const contained = geometry::detail::all_ranges_of(b, [&](auto const& range)
    {
        for (auto const& point : boost::make_iterator_range(range))
        {
            auto const hits = strategy.equality_bound_hits(point, bounds);
            if (hits < 0) return false;
            reached |= unsigned(hits);
        }
        return true;
    });
    // Containment alone does not imply equality: all extrema must be reached.
    return contained && reached == Strategy::all_equality_bounds;
}

template <typename A, typename B, typename Strategy>
bool equality_can_match(A const&, B const&, Strategy const&, std::false_type)
{
    return true;
}

template <template <typename, typename> class Mask, typename A, typename B, typename Fallback>
bool default_predicate(A const& a, B const& b, Fallback const&, std::true_type)
{
    using cartesian_exact_default::family;
    using cartesian_exact_default::kind;
    using strategy = cartesian_exact_default::strategy_t<true, A, B>;
    using equals = std::is_same<Mask<A, B>, de9im::static_mask_equals_type<A, B>>;
    if (equals::value
        && (geometry::is_empty(a) || geometry::is_empty(b)))
        return geometry::is_empty(a) && geometry::is_empty(b);
    using areal_equals = std::integral_constant<bool, equals::value
        && kind<A>() == family::area && kind<B>() == family::area>;
    if (!equality_can_match(a, b, strategy{}, areal_equals{})) return false;
    return strategies::detail::with_operation_operands(strategy{}, a, b,
        [](auto const& first, auto const& second, auto const& bound)
        {
            return relate_impl<Mask, A, B>::apply(first, second, bound);
        });
}

template <template <typename, typename> class Mask, typename A, typename B, typename Fallback>
bool default_predicate(A const& a, B const& b, Fallback const& fallback, std::false_type)
{
    using strategy = cartesian_exact_default::strategy_t<false, A, B>;
    return fallback(a, b, strategy{});
}

template <template <typename, typename> class Mask, typename A, typename B, typename Fallback>
bool select_default_predicate(A const& a, B const& b, Fallback const& fallback, std::true_type)
{
    return default_predicate<Mask>(b, a, fallback, std::true_type{});
}

template <template <typename, typename> class Mask, typename A, typename B, typename Fallback>
bool select_default_predicate(A const& a, B const& b, Fallback const& fallback, std::false_type)
{
    using namespace cartesian_exact_default;
    constexpr auto first = kind<A>(), second = kind<B>();
    constexpr bool box_areal = first == family::box && second == family::area;
    constexpr bool uses_mask = relation<A, B> && (!box_areal
        || std::is_same<Mask<A, B>, de9im::static_mask_disjoint_type<A, B>>::value
        || std::is_same<Mask<A, B>, de9im::static_mask_equals_type<A, B>>::value
        || (first == family::box
            && (std::is_same<Mask<A, B>, de9im::static_mask_covered_by_type<A, B>>::value
                || std::is_same<Mask<A, B>, de9im::static_mask_overlaps_type<A, B>>::value)));
    return default_predicate<Mask>(a, b, fallback, std::integral_constant<bool, uses_mask>{});
}

template <template <typename, typename> class Mask, typename A, typename B, typename Fallback>
bool default_predicate(A const& a, B const& b, Fallback const& fallback)
{
    using namespace cartesian_exact_default;
    using reverse = std::integral_constant<bool, relation<B, A>
        && kind<A>() == family::area && kind<B>() == family::box
        && (std::is_same<Mask<A, B>, de9im::static_mask_equals_type<A, B>>::value
            || std::is_same<Mask<A, B>, de9im::static_mask_disjoint_type<A, B>>::value)>;
    return select_default_predicate<Mask>(a, b, fallback, reverse{});
}

}}}} // namespace boost::geometry::detail::relate

#endif
