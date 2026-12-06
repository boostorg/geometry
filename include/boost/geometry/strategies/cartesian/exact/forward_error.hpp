// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Licensed under the Boost Software License, Version 1.0.
// http://www.boost.org/LICENSE_1_0.txt

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_FORWARD_ERROR_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_FORWARD_ERROR_HPP

#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

#include <boost/geometry/strategies/cartesian/detail/linear_formula.hpp>
#include <boost/geometry/strategies/cartesian/exact/arithmetic.hpp>
#include <boost/geometry/strategies/cartesian/exact/native_traits.hpp>

#include <boost/geometry/util/detail/semi_static_error.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{
namespace exact_cartesian { namespace forward_error
{

// Absolute forward errors: |exact_coordinate - value[d]| <= error[d].
// Errors include any preceding native-integer conversion. No interval
// arithmetic, expression ownership, allocation, or exact fallback is hidden here.
using point_approximation = std::array<scalar_approximation, 2>;

namespace detail
{
constexpr double u = std::numeric_limits<double>::epsilon() / 2;
constexpr double rho = 2 * u;

// FP overflow/underflow (including in residual/error evaluation) is outside
// this first-stage contract. All formulas use fl(z)=z(1+delta), |delta|<=u.
// Posterior single-operation error is <=u/(1-u)*|fl(z)| < rho*|fl(z)|.
// Each fixed nonnegative error polynomial below has a path of <=16 rounded
// operations. Its computed value is >=(1-u)^16 times the real polynomial.
// The final multiplication is also rounded: (1+64u)(1-u)^17 > 1 for u=2^-53.
// Hence this STATIC inflation covers positive-bound evaluation roundoff too.
inline double inflate(double value)
{ return (1 + 64 * u) * value; }

template <typename T>
inline scalar_approximation native(T value, std::true_type)
{
    double const converted = static_cast<double>(value);
    bool const negative = std::is_signed<T>::value && value < 0;
    std::uint64_t const magnitude = negative ? std::uint64_t(0) - std::uint64_t(value)
                                             : std::uint64_t(value);
    double const absolute = std::abs(converted);
    // The maximum uint64_t can round to the first out-of-range double.
    constexpr auto bits = std::numeric_limits<std::uint64_t>::digits;
    constexpr double limit = 2.0 * (std::uint64_t{1} << (bits - 1));
    bool const exact = absolute < limit
        && static_cast<std::uint64_t>(absolute) == magnitude;
    // An integer-to-double conversion selects an adjacent binary64 value.
    // Its full adjacent-ULP error is <=2u*|converted|. This power-of-two
    // scaling is exact under the no-under/overflow contract, even if the
    // implementation selects either neighbour instead of nearest-even.
    return {converted, exact ? 0 : (rho * absolute)};
}

template <typename T>
inline scalar_approximation native(T value, std::false_type)
{
    return {static_cast<double>(value), 0};
}

inline bool exact_coordinates(point_approximation const& point)
{ return point[0].error == 0 && point[1].error == 0; }

// Exact-converted inputs need only a product-magnitude bound. The 8u
// coefficient encloses three product roundings and the final sum/difference,
// including rounding of the magnitude itself (no underflow on this path).
constexpr double native_determinant_units = 8;

struct enclosed_bilinear_ops
{
    struct delta
    {
        double value, ea, eb;
        bool exact() const { return ea == 0 && eb == 0; }
        double error() const
        {
            return inflate((ea + eb) + rho * std::abs(value));
        }
    };

    using vector = linear_formula::xy<delta>;

    static vector difference(point_approximation const& a, point_approximation const& b)
    {
        return linear_formula::difference(a, b, [](auto const& x, auto const& y)
        { return delta{x.value - y.value, x.error, y.error}; });
    }

    static scalar_approximation cross(vector const& a, vector const& b)
    {
        auto const& w = b[1];
        auto const& z = b[0];
        double const p = a[0].value * w.value;
        double const q = a[1].value * z.value;
        double const value = p - q;
        double const magnitude = std::abs(p) + std::abs(q);
        if (a[0].exact() && a[1].exact() && w.exact() && z.exact())
            return {value, (native_determinant_units * u) * magnitude};

        // Posterior error of the two products and the final operation.
        double error = rho * (magnitude + std::abs(value));
        auto add_perturbation = [&](delta const& x, delta const& y)
        {
            // |(x+Ex)(y+Ey)-xy| <= |x|Ey+|y|Ex+ExEy.
            double const ex = x.error(), ey = y.error();
            error += std::abs(x.value) * ey;
            error += std::abs(y.value) * ex;
            error += ex * ey;
        };
        add_perturbation(a[0], w);
        add_perturbation(a[1], z);
        return {value, inflate(error)};
    }

};

} // namespace detail

template <typename CoordinateType>
inline scalar_approximation native_approximation(CoordinateType value)
{
    static_assert(native_coordinate_supported<CoordinateType>::value, "Expected a native coordinate");
    return detail::native(value, std::is_integral<CoordinateType>{});
}

inline bool try_orientation_sign(point_approximation const& a, point_approximation const& b,
                              point_approximation const& p, int& output)
{
    if (!geometry::detail::semi_static_error::filters_enabled) return false;
    return linear_formula::orientation(detail::enclosed_bilinear_ops{}, a, b, p).try_sign<true>(output);
}

inline bool try_compare_scalars(scalar_approximation const& a, scalar_approximation const& b, int& output)
{
    if (!geometry::detail::semi_static_error::filters_enabled) return false;
    if (a.error == 0 && b.error == 0)
    {
        output = (a.value > b.value) - (a.value < b.value);
        return true;
    }
    double const value = a.value - b.value;
    // RN is monotone and symmetric. RN(|a-b|) > RN(ea+eb) implies
    // |a-b| > ea+eb, even when both rounded quantities round down.
    double const error = a.error + b.error;
    if (!(std::abs(value) > error)) return false;
    output = value > 0 ? 1 : -1;
    return true;
}

} // namespace forward_error
} // namespace exact_cartesian
}}}} // namespace boost::geometry::strategies::detail

#endif
