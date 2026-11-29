// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_OPERATION_BINDING_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_OPERATION_BINDING_HPP

#include <utility>
#include <boost/geometry/strategies/relate/services.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Strategy, typename A, typename B, typename Apply>
decltype(auto) with_predicate_operands(Strategy const& strategy, A const& a, B const& b, Apply&& run)
{
    auto const& predicate = relate::services::predicate_strategy<Strategy>::get(strategy, a, b);
    return predicate.with_operands(predicate, a, b, std::forward<Apply>(run));
}

}}}}

#endif
