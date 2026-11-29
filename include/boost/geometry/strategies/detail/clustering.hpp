// Boost.Geometry
// Copyright (c) 2021 Barend Gehrels, Amsterdam, the Netherlands.
// Modifications copyright (c) 2024 Oracle and/or its affiliates.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_DETAIL_CLUSTERING_HPP
#define BOOST_GEOMETRY_STRATEGIES_DETAIL_CLUSTERING_HPP

#include <type_traits>
#include <boost/geometry/strategies/detail/approximately_equals.hpp>
#include <boost/geometry/core/coordinate_type.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{

struct sweep_clustering
{
    template <typename Point>
    static bool above(Point const& a, Point const& b)
    {
        return geometry::get<1>(a) > geometry::get<1>(b);
    }

    template <typename Point>
    static bool equals(Point const& a, Point const& b)
    {
        using coordinate = coordinate_type_t<Point>;
        if (std::is_integral<coordinate>::value)
        {
            return geometry::get<0>(a) == geometry::get<0>(b)
                && geometry::get<1>(a) == geometry::get<1>(b);
        }
        static auto const multiplier
            = common_approximately_equals_epsilon_multiplier<coordinate>::value();
        return approximately_equals(a, b, multiplier);
    }

    template <typename Point>
    static bool past_window(Point const& a, Point const& b)
    {
        auto const difference = geometry::get<1>(a) - geometry::get<1>(b);
        using coordinate = typename std::decay<decltype(difference)>::type;
        if (std::is_integral<coordinate_type_t<Point>>::value)
        {
            return difference > 0;
        }
        static auto const multiplier
            = common_approximately_equals_epsilon_multiplier<coordinate>::value();
        coordinate const limit = coordinate(1) / multiplier;
        return difference > limit;
    }
};

}}}} // namespace boost::geometry::strategies::detail

#endif
