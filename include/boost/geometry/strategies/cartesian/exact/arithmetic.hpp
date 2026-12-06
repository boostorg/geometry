// Boost.Geometry
//
// Copyright (c) 2026 Tinko Bartels, Berlin, Germany.
//
// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ARITHMETIC_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ARITHMETIC_HPP

#if defined(__FAST_MATH__) || defined(_M_FP_FAST) || defined(__ASSOCIATIVE_MATH__) \
    || (defined(__FINITE_MATH_ONLY__) && __FINITE_MATH_ONLY__ > 0)
#include <boost/config/pragma_message.hpp>
BOOST_PRAGMA_MESSAGE("WARNING: exact Cartesian guarantees do not apply with fast-math or reassociation.")
#endif

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace boost { namespace geometry { namespace strategies { namespace detail
{
namespace exact_cartesian
{

// A floating-point head and an absolute error bound.
// The head is finite and |exact_value - value| <= error.
struct scalar_approximation
{
    double value = 0;
    double error = 0;

    // A nonnegative error bound cannot certify a sign unless the head clears it.
    template <bool CertifyZero>
    bool try_sign(int& result) const
    {
        if (value > error) { result = 1; return true; }
        if (value < -error) { result = -1; return true; }
        if (CertifyZero && value == 0 && error == 0) { result = 0; return true; }
        return false;
    }

    // Round outwards for search bounds. Uncertified values cannot prune.
    double lower_bound() const
    {
        auto const limit = -(std::numeric_limits<double>::max)();
        return error == 0 ? value
            : (std::max)(limit, std::nextafter(value - error, limit));
    }

    double upper_bound() const
    {
        auto const limit = (std::numeric_limits<double>::max)();
        return error == 0 ? value
            : (std::min)(limit, std::nextafter(value + error, limit));
    }
};

// Parameterized so the umbrella can check the format on instantiation.
template <typename>
constexpr bool binary64_supported = std::numeric_limits<double>::is_iec559
    && std::numeric_limits<double>::radix == 2
    && std::numeric_limits<double>::digits == 53
    && std::numeric_limits<double>::min_exponent == -1021
    && std::numeric_limits<double>::max_exponent == 1024;

} // namespace exact_cartesian
}}}} // namespace boost::geometry::strategies::detail

#endif // BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_ARITHMETIC_HPP
