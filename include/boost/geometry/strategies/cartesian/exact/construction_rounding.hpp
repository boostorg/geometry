// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_CONSTRUCTION_ROUNDING_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_CONSTRUCTION_ROUNDING_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <type_traits>

#include <boost/config.hpp>
#include <boost/geometry/strategies/cartesian/detail/linear_formula.hpp>
#include <boost/geometry/strategies/cartesian/exact/arithmetic.hpp>
#include <boost/geometry/strategies/cartesian/exact/expansion_geometry.hpp>
#include <boost/geometry/strategies/cartesian/exact/forward_error.hpp>
#include <boost/geometry/util/detail/expansion.hpp>
#include <boost/geometry/util/detail/semi_static_error.hpp>

#include <boost/geometry/util/detail/precise_fp.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian { namespace construction_rounding
{

// IEEE binary64, nearest/ties-even, no fast-math.
// FP overflow/underflow in first-stage arithmetic is outside the contract.
// Producers are {ax,ay,bx,by,cx,cy,dx,dy}.
namespace detail
{
namespace fe = forward_error;

// Initial certificate and determinant retries.
struct native_intersection_heads
{
    double ux, uy, numerator, denominator, mt, md;
};

inline double denominator_lower_bound(double magnitude, double error)
{
    // (1-2u)*(1+u)^2 < 1 covers rounding both operations.
    return (1 - 2 * fe::detail::u) * (magnitude - error);
}

// The retry consumes the rounded determinant of separately rounded products.
BOOST_GEOMETRY_DETAIL_PRECISE_FP_BEGIN

struct intersection_ops
{
    using point = linear_formula::xy<double>;

    static point difference(point const& a, point const& b)
    {
        return linear_formula::difference(a, b, [](double x, double y) { return x - y; });
    }

    struct determinant_head { double value, magnitude; };
    static determinant_head cross(point const& a, point const& b)
    {
        double const left = a[0] * b[1], right = a[1] * b[0];
        return {left - right, std::abs(left) + std::abs(right)};
    }
};

BOOST_GEOMETRY_DETAIL_PRECISE_FP_END

// This evaluator takes exactly represented endpoint coordinates.
template <typename Ops>
inline auto intersection_terms(Ops const& ops, std::array<double, 8> const& p)
{
    using point = linear_formula::xy<double>;
    return linear_formula::affine_intersection(ops,
        point{{p[0], p[1]}}, point{{p[2], p[3]}}, point{{p[4], p[5]}}, point{{p[6], p[7]}});
}

inline auto intersection_candidate(std::array<double, 8> const& p,
                                   native_intersection_heads const& heads, double parameter)
{
    return linear_formula::affine_point(linear_formula::xy<double>{{p[0], p[1]}}, parameter,
        linear_formula::xy<double>{{heads.ux, heads.uy}},
        [](double t, double u, double a) { return std::fma(t, u, a); });
}

inline native_intersection_heads intersection_heads(std::array<double, 8> const& p)
{
    auto const terms = intersection_terms(intersection_ops{}, p);
    return {terms.direction[0], terms.direction[1], terms.numerator.value, terms.denominator.value,
            terms.numerator.magnitude, terms.denominator.magnitude};
}

constexpr double inverse_unit_roundoff = 1 / fe::detail::u;

inline double scaled_division_residual(double t, double d, double n)
{
    // With p significand bits, ilogb(t)+ilogb(d) >= ilogb(n)-1 for n != 0,
    // so the grid of t*d is no finer than 2^(ilogb(n)-(2*p-1)).
    // The residual lies on that grid and |n-t*d| <= u*|n|, so it fits
    // in p bits. The residual and its scaling must not underflow or overflow.
    return std::abs(std::fma(-t, d, n)) * inverse_unit_roundoff;
}

inline bool can_tighten_axis(double direction, double z, double height, double threshold)
{
    return std::abs(direction) * height < std::abs(z) * threshold;
}

inline auto determinant_tails(double ax, double ay, double bx, double by, double head)
{
    using namespace geometry::detail::precise_math;
    auto const p = two_product(ax, by), q = two_product(ay, bx);
    return std::array<double, 3>{{two_diff_tail(p[0], q[0], head), p[1], q[1]}};
}

inline double residual_height(double at, double lower, double residual, double et, double ed)
{
    return std::fma(at, lower, residual + std::fma(at, ed, et));
}

// Budget in units of u for the ORIGINAL head k = RN(p-q). Requires all
// four endpoint differences to be exact. The three EFT tails ep, eq, ek
// give det-k = ek+ep-eq exactly. For s=RN(ep-eq), r=RN(ek+s), the
// posterior rounding bound gives |det-k| <= (|r|+u*|s|)/(1-u).
// The factor 2 covers this denominator and the rounded nonnegative sum:
// 2*(1-u)^2 > 1.
inline double determinant_budget(double ax, double ay, double bx, double by, double k)
{
    auto const tails = determinant_tails(ax, ay, bx, by, k);
    double const s = tails[1] - tails[2];
    double const r = tails[0] + s;
    return 2 * std::fma(inverse_unit_roundoff, std::abs(r), std::abs(s));
}

// Tighten the ORIGINAL head, not a compensated replacement. The signed
// linear terms may cancel each other or the exact product/subtraction tails.
// Let M be RN(|p|+|q|). Without underflow or overflow, the sums of the exact
// and rounded product magnitudes are each <= 2*M. The three product/head
// tails total <= 4*u*M and the four linear terms total <= 5*u*M. Therefore
// for M > 0 each of the six rounded intermediates has magnitude < 16*u*M
// (even after accumulating earlier rounding errors). The two omitted
// quadratic terms total <= 3*u*u*M because |tail| <= u*|head|/(1-u).
// 128*u*M covers those errors in units of u; (1+4*u)*(1-u)^2 > 1
// covers evaluation of the final nonnegative bound.
inline double cross_term_budget(double ax, double ay, double bx, double by, double k,
                                double axt, double ayt, double bxt, double byt, double magnitude)
{
    constexpr double u = fe::detail::u;
    auto const tails = determinant_tails(ax, ay, bx, by, k);
    double r = tails[0] + (tails[1] - tails[2]);
    r = std::fma(ax, byt, r);
    r = std::fma(axt, by, r);
    r = std::fma(-ay, bxt, r);
    r = std::fma(-ayt, bx, r);
    return (1 + 4 * u) * std::fma(128 * u, magnitude, inverse_unit_roundoff * std::abs(r));
}

// Keep the original quotient, candidate and certified lower bound. This
// slow path is reached only if removing the determinant and quotient errors
// could help at least one axis. Keep it out of the initial filter.
BOOST_NOINLINE inline double retry_determinants(std::array<double, 8> const& p,
    native_intersection_heads const& heads, double t, double lower, double threshold,
    std::array<double, 2> const& z, std::array<bool, 2> const& accepted)
{
    double const at = std::abs(t);
    double const residual = scaled_division_residual(t, heads.denominator, heads.numerator);
    auto height = [&](double et, double ed)
    { return residual_height(at, lower, residual, et, ed); };
    constexpr double units = fe::detail::native_determinant_units;
    double et = units * heads.mt, ed = units * heads.md;
    double h = height(et, ed);
    auto can_improve = [&](double optimistic)
    {
        auto axis = [&](std::size_t i, double dir)
        {
            return !accepted[i] && can_tighten_axis(dir, z[i], optimistic, threshold)
                && !can_tighten_axis(dir, z[i], h, threshold);
        };
        return axis(0, heads.ux) || axis(1, heads.uy);
    };
    // With t and L fixed, the three nonnegative rounded operations in
    // height are monotone in each budget. If even perfect determinants
    // cannot rescue another axis, don't recover any tails.
    if (!can_improve(height(0, 0))) return h;

    using geometry::detail::precise_math::two_diff_tail;
    double const vx = p[6] - p[4], vy = p[7] - p[5];
    double const vxt = two_diff_tail(p[6], p[4], vx);
    double const vyt = two_diff_tail(p[7], p[5], vy);
    auto tighten = [&](bool denominator)
    {
        std::size_t const i = denominator ? 2 : 4;
        double const x = denominator ? heads.ux : p[4] - p[0];
        double const y = denominator ? heads.uy : p[5] - p[1];
        double const xt = two_diff_tail(p[i], p[0], x);
        double const yt = two_diff_tail(p[i + 1], p[1], y);
        double const k = denominator ? heads.denominator : heads.numerator;
        double const tightened = xt == 0 && yt == 0 && vxt == 0 && vyt == 0
            ? determinant_budget(x, y, vx, vy, k)
            : cross_term_budget(x, y, vx, vy, k, xt, yt, vxt, vyt,
                                denominator ? heads.md : heads.mt);
        auto& budget = denominator ? ed : et;
        budget = (std::min)(budget, tightened);
        h = height(et, ed);
    };
    bool const denominator_first = at * ed > et;
    tighten(denominator_first);
    // Don't tighten the other determinant unless erasing its entire
    // contribution would certify an axis which still fails.
    if (can_improve(denominator_first ? height(0, ed) : height(et, 0)))
        tighten(!denominator_first);
    return h;
}

template <typename C>
inline bool represented(std::array<C, 8> const& input, std::array<double, 8>& output)
{
    for (std::size_t i = 0; i < input.size(); ++i)
    {
        auto const estimate = fe::native_approximation(input[i]);
        if (estimate.error != 0) return false;
        output[i] = estimate.value;
    }
    return true;
}

// Expansion fallback for exactly represented endpoints.
using geometry::detail::precise_math::expansion;

// Test the exact quotient against a rounding midpoint without division.
template <std::size_t N, std::size_t W, typename Output>
bool try_round_quotient(expansion<N> const& n, expansion<W> const& d, Output& output)
{
    int const ds = d.sign();
    if (ds == 0) return false;
    if (n.sign() == 0) { output = 0; return true; }
    if (std::is_same<Output, double>::value && n.size == 1 && d.size == 1)
    {
        output = static_cast<Output>(n.components[0] / d.components[0]);
        return std::isfinite(output);
    }
    Output candidate = static_cast<Output>(n.estimate() / d.estimate());
    while (std::isfinite(candidate))
    {
        auto const residual = n - d * static_cast<double>(candidate);
        int const rs = residual.sign();
        if (rs == 0) { output = candidate; return true; }
        Output const infinity = (std::numeric_limits<Output>::infinity)();
        Output const next = std::nextafter(candidate, rs * ds > 0 ? infinity : -infinity);
        double const q = candidate;
        double const step = std::isfinite(next) ? double(next) - q
            : q - std::nextafter(candidate, Output(0));
        int const order = (residual * 2. - d * step).sign() * rs;
        if (order < 0 || (order == 0 && std::fmod(q, 2 * step) == 0))
        {
            output = candidate;
            return true;
        }
        if (order == 0)
        {
            output = next;
            return std::isfinite(next);
        }
        candidate = next;
    }
    return false;
}

inline double smaller_half_spacing(double q)
{
    // The smaller adjacent spacing at an exact power of two is the one
    // toward zero. Leave the extreme exponents to the expansion stage.
    std::uint64_t bits;
    std::memcpy(&bits, &q, sizeof(bits));
    constexpr int fraction_bits = std::numeric_limits<double>::digits - 1;
    constexpr int exponent_mask = 2 * std::numeric_limits<double>::max_exponent - 1;
    constexpr auto fraction = (std::uint64_t{1} << fraction_bits) - 1;
    auto exponent = int((bits >> fraction_bits) & exponent_mask);
    if (exponent <= fraction_bits + 2 || exponent == exponent_mask) return 0;
    exponent -= fraction_bits + 1 + ((bits & fraction) == 0);
    bits = std::uint64_t(exponent) << fraction_bits;
    double result;
    std::memcpy(&result, &bits, sizeof(result));
    return result;
}

inline bool nearest_axis_passes(double a, double direction, double t, double candidate,
                                double height, double lower)
{
    constexpr double u = fe::detail::u;
    auto const shift = a - candidate;
    auto const tail = geometry::detail::precise_math::two_diff_tail(a, candidate, shift);
    auto const residual = std::fma(t, direction, shift);
    // The determinant error budget bounds |Y-(a+t*direction)| by
    // u*|direction|*height/(lower*(1-u)^4). The exact affine
    // residual is residual+tail up to the FMA rounding. Inflate
    // the nonnegative sum for both bounds and evaluate in units of lower
    // to avoid division. The inflation also covers rounding the RHS.
    auto const bound = (1 + 32 * u) * std::fma(lower, std::abs(residual) + std::abs(tail),
                                               u * (std::abs(direction) * height));
    return bound < lower * smaller_half_spacing(candidate);
}

inline std::array<bool, 2> certify_nearest_intersection(
    std::array<double, 8> const& support_coordinates, std::array<double, 2>& output)
{
    constexpr double u = fe::detail::u;
    std::array<bool, 2> accepted{};
    for (std::size_t axis = 0; axis < 2; ++axis)
    {
        auto const from = support_coordinates[axis] == support_coordinates[axis + 2] ? axis : axis + 4;
        if (support_coordinates[from] == support_coordinates[from + 2])
        {
            output[axis] = support_coordinates[from] == 0 ? 0.0 : support_coordinates[from];
            accepted[axis] = true;
        }
    }
    if (accepted[0] && accepted[1]) return accepted;
    auto const span = [&](std::size_t i)
    {
        return (std::max)(std::abs(support_coordinates[i + 2] - support_coordinates[i]),
                          std::abs(support_coordinates[i + 3] - support_coordinates[i + 1]));
    };
    bool const swap = span(4) < 0.5 * span(0);
    std::array<double, 8> swapped;
    if (swap)
        swapped = {{support_coordinates[4], support_coordinates[5], support_coordinates[6], support_coordinates[7],
                    support_coordinates[0], support_coordinates[1], support_coordinates[2], support_coordinates[3]}};
    auto const& p = swap ? swapped : support_coordinates;
    auto const heads = intersection_heads(p);
    constexpr double k = fe::detail::native_determinant_units;
    double const d = std::abs(heads.denominator), ed = k * u * heads.md;
    if (!(d > ed)) return accepted;
    double const lower = denominator_lower_bound(d, ed);
    double const t = heads.numerator / heads.denominator, at = std::abs(t);
    double const v = std::fma(at, heads.md, heads.mt);
    double const h = std::fma(at, lower, std::fma(k, v, std::abs(heads.numerator)));
    auto const z = intersection_candidate(p, heads, t);
    std::array<double, 2> const direction{{heads.ux, heads.uy}};
    auto const try_axes = [&](double height)
    {
        for (std::size_t i = 0; i != 2; ++i)
            if (!accepted[i] && nearest_axis_passes(p[i], direction[i], t, z[i], height, lower))
            {
                output[i] = z[i];
                accepted[i] = true;
            }
    };
    try_axes(h);
    if (!accepted[0] || !accepted[1])
    {
        double const optimistic = at * lower;
        if ((!accepted[0] && can_tighten_axis(heads.ux, z[0], optimistic, lower))
            || (!accepted[1] && can_tighten_axis(heads.uy, z[1], optimistic, lower)))
            try_axes(retry_determinants(p, heads, t, lower, lower, z, accepted));
    }
    return accepted;
}

} // namespace detail

// Enclose the true coordinate by half a normal-format spacing or more.
inline scalar_approximation enclose(double value)
{
    return {value, forward_error::detail::u
        * (std::max)(std::abs(value), (std::numeric_limits<double>::min)())};
}

inline auto certify_nearest(std::array<double, 8> const& coordinates,
                            std::array<double, 2>& output)
{
    return detail::certify_nearest_intersection(coordinates, output);
}

template <typename C>
inline auto certify_nearest(std::array<C, 8> const& coordinates,
                            std::array<double, 2>& output)
{
    std::array<double, 8> native;
    return detail::represented(coordinates, native)
        ? detail::certify_nearest_intersection(native, output) : std::array<bool, 2>{};
}

template <typename C>
std::array<double, 2> intersection_approximation(std::array<C, 8> const& support_coordinates)
{
    std::array<double, 2> approximate;
    auto const accepted = geometry::detail::semi_static_error::filters_enabled
        ? certify_nearest(support_coordinates, approximate) : std::array<bool, 2>{};
    if (accepted[0] && accepted[1]) return approximate;

    auto const exact = expand_intersection(support_coordinates);
    auto const refine = [&](std::size_t axis, auto const& numerator)
    {
        if (!accepted[axis]
            && !detail::try_round_quotient(numerator, exact.w, approximate[axis]))
            throw std::domain_error("Intersection has no finite Cartesian approximation");
    };
    refine(0, exact.x);
    refine(1, exact.y);
    return approximate;
}

}}}}}} // namespace boost::geometry::strategies::detail::exact_cartesian::construction_rounding

#endif
