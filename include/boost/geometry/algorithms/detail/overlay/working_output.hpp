// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Licensed under the Boost Software License, Version 1.0.
// http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_WORKING_OUTPUT_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_WORKING_OUTPUT_HPP

#include <type_traits>

namespace boost { namespace geometry { namespace detail { namespace overlay
{

template <typename Collection, typename Strategy, typename Apply>
inline bool with_working_output(Collection& output, Strategy const& strategy, Apply apply)
{
    using working_type = typename std::decay_t<decltype(strategy.output())>::template working_type<Collection>;
    if constexpr (std::is_same<Collection, working_type>::value)
    {
        return apply(output);
    }
    else
    {
        // Keep unrounded geometry until the operation completes, then convert
        // it while the strategy's intersection data is still available.
        working_type working;
        bool const result = apply(working);
        strategy.output().append(working, output);
        return result;
    }
}

}}}} // namespace boost::geometry::detail::overlay

#endif
