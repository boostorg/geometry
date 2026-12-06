// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_PREDICATE_DISPATCH_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_PREDICATE_DISPATCH_HPP

#include <type_traits>

#include <boost/geometry/strategies/cartesian/exact/coordinate_comparison.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

// Callers have already established collinearity. A nonconstant coordinate
// gives the sign of (b-a) . (p-b), including the endpoint and degenerate cases.
template <typename CoordinateType = void, typename OperationTypes = void,
          typename A, typename B, typename P>
inline int collinear_direction(A const& a, B const& b, P const& p)
{
    return compare_along_segment<CoordinateType, OperationTypes>(a, b, p, b);
}

}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian

#endif
