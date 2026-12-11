// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Licensed under the Boost Software License, Version 1.0.
// http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_WORKING_OUTPUT_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_WORKING_OUTPUT_HPP

#include <type_traits>
#include <boost/geometry/algorithms/detail/overlay/convert_output.hpp>
#include <boost/geometry/strategies/relate/intersection_types.hpp>
#include <boost/geometry/strategies/detail/operation_binding.hpp>

namespace boost { namespace geometry { namespace detail { namespace overlay
{

template <typename Working, typename Collection, typename Strategy, typename Apply>
inline bool with_working_output(Collection& output, Strategy const&, Apply const& apply, std::true_type)
{
    return apply(output);
}

template <typename Working, typename Collection, typename Strategy, typename Apply>
inline bool with_working_output(Collection& output, Strategy const& strategy, Apply const& apply,
                               std::false_type)
{
    // Keep the operation's intersection records alive through final output.
    Working working;
    bool const result = apply(working);
    auto const access = strategy.output();
    geometry::detail::conversion::output_converter<std::decay_t<decltype(access)>>(access)
        .append_output(working, output);
    return result;
}

template <typename Collection, typename Strategy, typename Apply>
inline bool with_working_output(Collection& output, Strategy const& strategy, Apply const& apply)
{
    using working = typename strategies::relate::services::overlay_output_type<Strategy, Collection>::type;
    return with_working_output<working>(output, strategy, apply, std::is_same<Collection, working>{});
}

template <typename Dispatch, typename A, typename B, typename Output, typename Strategy>
inline bool apply_set_operation(A const& a, B const& b, Output& out, Strategy const& strategy, std::true_type)
{
    Dispatch::apply(a, b, out, strategy);
    return true;
}

template <typename Dispatch, typename A, typename B, typename Output, typename Strategy>
inline bool apply_set_operation(A const& a, B const& b, Output& out, Strategy const& strategy, std::false_type)
{
    return Dispatch::apply(a, b, out, strategy);
}

template <template <typename...> class Dispatch, typename A, typename B, typename Output, typename Strategy>
inline bool apply_set_operation(A const& a, B const& b, Output& out, Strategy const& strategy)
{
    return strategies::detail::with_operation_operands(strategy, a, b,
        [&](auto const& first, auto const& second, auto const& bound)
        {
            return with_working_output(out, bound, [&](auto& working)
            {
                using dispatch = Dispatch<A, B, std::decay_t<decltype(working)>>;
                using no_result = std::is_void<decltype(dispatch::apply(first, second, working, bound))>;
                return apply_set_operation<dispatch>(first, second, working, bound, no_result{});
            });
        });
}

}}}} // namespace boost::geometry::detail::overlay

#endif
