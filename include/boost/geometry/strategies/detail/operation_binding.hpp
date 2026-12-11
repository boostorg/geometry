// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_OPERATION_BINDING_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_OPERATION_BINDING_HPP

#include <utility>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

// An opt-in strategy can supply operation-local geometries as well as a kernel.
template <typename Strategy, typename A, typename B, typename Apply>
decltype(auto) with_operation_operands(Strategy const& strategy, A const& a, B const& b, Apply&& run)
{
    return strategy.with_operands(strategy, a, b, std::forward<Apply>(run));
}

}}}}

#endif
