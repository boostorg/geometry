// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_LINEAR_FORMULA_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_LINEAR_FORMULA_HPP

#include <array>
#include <cstddef>
#include <tuple>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace linear_formula
{

template <typename T>
using xy = std::array<T, 2>;

template <typename A, typename B, typename Subtract>
inline auto difference(A const& a, B const& b, Subtract subtract)
{
    using scalar = decltype(subtract(b[0], a[0]));
    return xy<scalar>{{subtract(b[0], a[0]), subtract(b[1], a[1])}};
}

template <typename Ops, typename A, typename B, typename P>
inline auto orientation(Ops const& ops, A const& a, B const& b, P const& p)
{
    return ops.cross(ops.difference(a, b), ops.difference(a, p));
}

template <typename U, typename T, typename D>
struct intersection_terms
{
    U direction;
    T numerator;
    D denominator;
};

// A + (T / D) * U, where U = B-A, T = (C-A) x (D-C), D = U x (D-C).
// The filter computes each determinant together with the sum of the absolute values of its products.
template <typename Ops, typename A, typename B, typename C, typename D>
inline auto affine_intersection(Ops const& ops, A const& a, B const& b,
                               C const& c, D const& d)
{
    auto u = ops.difference(a, b);
    auto const v = ops.difference(c, d);
    using numerator = decltype(ops.cross(ops.difference(a, c), v));
    using denominator = decltype(ops.cross(u, v));
    return intersection_terms<decltype(u), numerator, denominator>
        {u, ops.cross(ops.difference(a, c), v), ops.cross(u, v)};
}

template <typename Point, typename Ratio, typename Direction, typename MultiplyAdd>
inline auto affine_point(Point const& origin, Ratio const& parameter,
                         Direction const& direction, MultiplyAdd multiply_add)
{
    using scalar = decltype(multiply_add(parameter, direction[0], origin[0]));
    return xy<scalar>{{multiply_add(parameter, direction[0], origin[0]),
                       multiply_add(parameter, direction[1], origin[1])}};
}

// Projective rewrite of the same construction. Preserve (X,Y,W) without
// division; the caller owns the binary scale and sign normalization.
template <typename Linear, typename Constant>
struct line { Linear a, b; Constant c; };

template <typename Ops, typename P>
inline auto through(Ops const& ops, P const& a, P const& b)
{
    using linear = decltype(ops.subtract(a[1], b[1]));
    using constant = decltype(ops.product_difference(a[0], b[1], a[1], b[0]));
    return line<linear, constant>{
        ops.subtract(a[1], b[1]),
        ops.subtract(b[0], a[0]),
        ops.product_difference(a[0], b[1], a[1], b[0])};
}

template <typename X, typename W>
struct projective_point { X x, y; W w; };

template <std::size_t D, typename L, typename ProductDifference>
inline auto meet_component(L const& a, L const& b, ProductDifference evaluate)
{
    constexpr std::size_t i = (D + 1) % 3, j = (D + 2) % 3;
    auto const first = std::tie(a.a, a.b, a.c), second = std::tie(b.a, b.b, b.c);
    return evaluate(std::get<i>(first), std::get<j>(second),
                    std::get<j>(first), std::get<i>(second));
}

template <typename Ops, typename L>
inline auto meet(Ops const& ops, L const& a, L const& b)
{
    auto const evaluate = [&](auto const& p, auto const& q, auto const& r, auto const& s)
    { return ops.product_difference(p, q, r, s); };
    using numerator = decltype(meet_component<0>(a, b, evaluate));
    using denominator = decltype(meet_component<2>(a, b, evaluate));
    return projective_point<numerator, denominator>{
        meet_component<0>(a, b, evaluate),
        meet_component<1>(a, b, evaluate),
        meet_component<2>(a, b, evaluate)};
}

}}}}} // namespace boost::geometry::strategies::detail::linear_formula

#endif
