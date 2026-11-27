// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Licensed under the Boost Software License, Version 1.0.
// http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_TURN_CONTAINER_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_TURN_CONTAINER_HPP

#include <type_traits>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

// Local storage is valid only when no turn point outlives its container.
enum class turn_storage { operation, local };

template <typename DefaultContainer, turn_storage Storage = turn_storage::operation, typename Strategy>
inline decltype(auto) make_turn_container(Strategy const& strategy)
{
    auto const hook = [](auto const& s) -> decltype(
        s.template make_turn_container<DefaultContainer, Storage == turn_storage::local>())
    {
        return s.template make_turn_container<DefaultContainer, Storage == turn_storage::local>();
    };
    if constexpr (std::is_invocable_v<decltype(hook), Strategy const&>)
        return hook(strategy);
    else
        return DefaultContainer{};
}

}}}} // namespace boost::geometry::strategies::detail

#endif // BOOST_GEOMETRY_STRATEGIES_DETAIL_TURN_CONTAINER_HPP
