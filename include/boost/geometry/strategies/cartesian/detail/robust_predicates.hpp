// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2019 Tinko Bartels, Berlin, Germany.
// Copyright (c) 2023 Adam Wulkiewicz, Lodz, Poland.

// Contributed and/or modified by Tinko Bartels,
//   as part of Google Summer of Code 2019 program.

// This file was modified by Oracle on 2021.
// Modifications copyright (c) 2021, Oracle and/or its affiliates.
// Contributed and/or modified by Vissarion Fisikopoulos, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_ROBUST_PREDICATES_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_ROBUST_PREDICATES_HPP

#include <array>
#include <cmath>
#include <cstddef>
#include <limits>

#include <boost/geometry/util/condition.hpp>
#include <boost/geometry/util/detail/expansion.hpp>
#include <boost/geometry/util/detail/semi_static_error.hpp>

// The following code is based on "Adaptive Precision Floating-Point Arithmetic
// and Fast Robust Geometric Predicates" by Richard Shewchuk,
// J. Discrete Comput Geom (1997) 18: 305. https://doi.org/10.1007/PL00009321

namespace boost { namespace geometry
{

namespace detail { namespace precise_math
{

template<typename FloatingPoint>
struct vec2d
{
    FloatingPoint x;
    FloatingPoint y;
};

template <typename FloatingPoint>
inline expansion<4, FloatingPoint> cross_product_expansion(vec2d<FloatingPoint> const& a,
                                                           vec2d<FloatingPoint> const& b)
{
    using scalar = expansion<1, FloatingPoint>;
    return scalar(a.x) * scalar(b.y) - scalar(a.y) * scalar(b.x);
}

template <typename FloatingPoint>
inline vec2d<FloatingPoint> difference_tail(vec2d<FloatingPoint> const& a, vec2d<FloatingPoint> const& b,
                                   vec2d<FloatingPoint> const& head)
{
    return {two_diff_tail(a.x, b.x, head.x), two_diff_tail(a.y, b.y, head.y)};
}

// The terms linear in the tails of cross(a + a_tail, b + b_tail).
template <typename FloatingPoint>
inline FloatingPoint cross_product_tail(vec2d<FloatingPoint> const& a, vec2d<FloatingPoint> const& b,
                               vec2d<FloatingPoint> const& a_tail, vec2d<FloatingPoint> const& b_tail)
{
    return (a.x * b_tail.y + b.y * a_tail.x) - (a.y * b_tail.x + b.x * a_tail.y);
}

template <typename FloatingPoint, std::size_t Robustness>
inline FloatingPoint orient2dtail(vec2d<FloatingPoint> const& p1,
                                  vec2d<FloatingPoint> const& p2,
                                  vec2d<FloatingPoint> const& p3,
                                  vec2d<FloatingPoint> a, vec2d<FloatingPoint> b,
                                  expansion<4, FloatingPoint> const& rounded,
                                  FloatingPoint det, FloatingPoint magnitude)
{
    constexpr bool filters_enabled = semi_static_error::filters_enabled || Robustness < 3;
    FloatingPoint const eps = std::numeric_limits<FloatingPoint>::epsilon();

    auto const a_tail = difference_tail(p1, p3, a);
    auto const b_tail = difference_tail(p2, p3, b);
    if (filters_enabled && a_tail.x == 0 && a_tail.y == 0 && b_tail.x == 0 && b_tail.y == 0)
    {
        return det;
    }

    // Stage C: add the first-order correction.
    FloatingPoint const coefficient = (2.25 + 8 * eps) * eps * eps;
    FloatingPoint const estimate_coefficient = (1.5 + 2 * eps) * eps;
    FloatingPoint const bound = coefficient * magnitude + estimate_coefficient * std::abs(det);
    det += cross_product_tail(a, b, a_tail, b_tail);
    if (BOOST_GEOMETRY_CONDITION(Robustness == 2)
        || (filters_enabled && std::abs(det) >= bound))
    {
        return det;
    }

    // Stage D: expand cross(a + a_tail, b + b_tail) exactly.
    auto const exact = (rounded + cross_product_expansion(a_tail, b))
                     + (cross_product_expansion(a, b_tail) + cross_product_expansion(a_tail, b_tail));
    return exact.size == 0 ? FloatingPoint(0) : exact.components[exact.size - 1];
}

template <typename FloatingPoint, std::size_t Robustness = 3, typename EpsPolicy>
inline FloatingPoint orient2d(vec2d<FloatingPoint> const& p1,
                              vec2d<FloatingPoint> const& p2,
                              vec2d<FloatingPoint> const& p3, EpsPolicy& eps_policy)
{
    namespace filter = geometry::detail::semi_static_error;
    constexpr bool filters_enabled = filter::filters_enabled || Robustness < 3;
    auto const ax = filter::difference<0, 0>(p1.x, p3.x);
    auto const ay = filter::difference<0, 0>(p1.y, p3.y);
    auto const bx = filter::difference<0, 0>(p2.x, p3.x);
    auto const by = filter::difference<0, 0>(p2.y, p3.y);
    eps_policy = EpsPolicy(ax.head, by.head, ay.head, bx.head);

    // Stage A: filter the determinant of the rounded differences.
    auto const left = filter::product(ax, by);
    auto const right = filter::product(ay, bx);
    FloatingPoint const det = left.head - right.head;

    if (BOOST_GEOMETRY_CONDITION(Robustness == 0))
    {
        return det;
    }

    FloatingPoint const magnitude = left.magnitude + right.magnitude;
    constexpr FloatingPoint coefficient = filter::native_sign_coefficient(left, right);
    if (filters_enabled && (std::abs(det) >= coefficient * magnitude
        || (left.head > 0 && right.head <= 0) || (left.head < 0 && right.head >= 0)))
    {
        return det;
    }

    // Stage B: evaluate the determinant exactly on the rounded differences.
    vec2d<FloatingPoint> const a{ax.head, ay.head}, b{bx.head, by.head};
    auto const rounded = cross_product_expansion(a, b);
    FloatingPoint const estimate = rounded.estimate();
    FloatingPoint const eps = std::numeric_limits<FloatingPoint>::epsilon();
    if (BOOST_GEOMETRY_CONDITION(Robustness == 1)
        || (filters_enabled && std::abs(estimate) >= (1 + 3 * eps) * eps * magnitude))
    {
        return estimate;
    }
    return orient2dtail<FloatingPoint, Robustness>(p1, p2, p3, a, b, rounded, estimate, magnitude);
}

// One term of the translated incircle determinant: |a|^2 cross(b, c).
// Keep the scaling by each coordinate separate to preserve the expansion
// addition order used by the stage-B estimate.
template <typename FloatingPoint>
inline expansion<32, FloatingPoint> incircle_term_expansion(vec2d<FloatingPoint> const& a,
                                                  vec2d<FloatingPoint> const& b,
                                                  vec2d<FloatingPoint> const& c)
{
    auto const cross = cross_product_expansion(b, c);
    return (cross * a.x) * a.x + (cross * a.y) * a.y;
}

// First-order correction to |a|^2 cross(b, c).
template <typename FloatingPoint>
inline FloatingPoint incircle_term_tail(vec2d<FloatingPoint> const& a, vec2d<FloatingPoint> const& a_tail,
                               FloatingPoint lift, FloatingPoint cross, FloatingPoint cross_tail)
{
    return lift * cross_tail + 2 * (a.x * a_tail.x + a.y * a_tail.y) * cross;
}

template <typename FloatingPoint, std::size_t Robustness = 2>
FloatingPoint incircle(std::array<FloatingPoint, 2> const& p1, std::array<FloatingPoint, 2> const& p2,
              std::array<FloatingPoint, 2> const& p3, std::array<FloatingPoint, 2> const& p4)
{
    vec2d<FloatingPoint> const origin{p4[0], p4[1]};
    vec2d<FloatingPoint> const a{p1[0] - origin.x, p1[1] - origin.y};
    vec2d<FloatingPoint> const b{p2[0] - origin.x, p2[1] - origin.y};
    vec2d<FloatingPoint> const c{p3[0] - origin.x, p3[1] - origin.y};

    // Stage A: sum the three cyclic terms |a|^2 cross(b, c).
    auto const terms = [](vec2d<FloatingPoint> const& u, vec2d<FloatingPoint> const& v)
    {
        return std::array<FloatingPoint, 2>{{u.x * v.y, u.y * v.x}};
    };
    auto const lift = [](vec2d<FloatingPoint> const& u) { return u.x * u.x + u.y * u.y; };
    auto const bc = terms(b, c), ca = terms(c, a), ab = terms(a, b);
    FloatingPoint const alift = lift(a), blift = lift(b), clift = lift(c);
    FloatingPoint const bc_cross = bc[0] - bc[1], ca_cross = ca[0] - ca[1], ab_cross = ab[0] - ab[1];
    FloatingPoint det = alift * bc_cross + blift * ca_cross + clift * ab_cross;
    if (BOOST_GEOMETRY_CONDITION(Robustness == 0))
    {
        return det;
    }

    auto const abs_sum = [](std::array<FloatingPoint, 2> const& xy)
    {
        return std::abs(xy[0]) + std::abs(xy[1]);
    };
    FloatingPoint const eps = std::numeric_limits<FloatingPoint>::epsilon();
    FloatingPoint const magnitude = abs_sum(bc) * alift + abs_sum(ca) * blift + abs_sum(ab) * clift;
    if (std::abs(det) > (5 + 24 * eps) * eps * magnitude)
    {
        return det;
    }

    // Stage B: the same formula, exact on the rounded differences.
    det = (incircle_term_expansion(a, b, c) + incircle_term_expansion(b, c, a)
         + incircle_term_expansion(c, a, b)).estimate();
    if (BOOST_GEOMETRY_CONDITION(Robustness == 1) || std::abs(det) >= (2 + 12 * eps) * eps * magnitude)
    {
        return det;
    }

    auto const a_tail = difference_tail(vec2d<FloatingPoint>{p1[0], p1[1]}, origin, a);
    auto const b_tail = difference_tail(vec2d<FloatingPoint>{p2[0], p2[1]}, origin, b);
    auto const c_tail = difference_tail(vec2d<FloatingPoint>{p3[0], p3[1]}, origin, c);
    if (a_tail.x == 0 && a_tail.y == 0 && b_tail.x == 0 && b_tail.y == 0
        && c_tail.x == 0 && c_tail.y == 0)
    {
        return det;
    }

    // Level 2 stops at the first-order correction, without certifying its sign.
    return det
        + (incircle_term_tail(a, a_tail, alift, bc_cross, cross_product_tail(b, c, b_tail, c_tail))
         + incircle_term_tail(b, b_tail, blift, ca_cross, cross_product_tail(c, a, c_tail, a_tail))
         + incircle_term_tail(c, c_tail, clift, ab_cross, cross_product_tail(a, b, a_tail, b_tail)));
}

}} // namespace detail::precise_math

}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_STRATEGIES_CARTESIAN_DETAIL_ROBUST_PREDICATES_HPP
