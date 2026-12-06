// Boost.Geometry
// Copyright (c) 2019 Tinko Bartels, Berlin, Germany.
// Copyright (c) 2021 Oracle and/or its affiliates.
// Copyright (c) 2023 Adam Wulkiewicz, Lodz, Poland.
// Copyright (c) 2026 Tinko Bartels.
//
// Contributed and/or modified by Tinko Bartels as part of Google Summer of Code 2019.
// Contributed and/or modified by Vissarion Fisikopoulos on behalf of Oracle.
//
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_UTIL_DETAIL_EXPANSION_HPP
#define BOOST_GEOMETRY_UTIL_DETAIL_EXPANSION_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <limits>
#include <numeric>
#include <type_traits>
#include <utility>

#include <boost/assert.hpp>

#include <boost/geometry/util/detail/precise_fp.hpp>

BOOST_GEOMETRY_DETAIL_PRECISE_FP_BEGIN

namespace boost { namespace geometry { namespace detail { namespace precise_math
{

// Nonzero nonoverlapping components occupy disjoint binary positions.
// Include subnormal bit positions so this is also a bound on the storage
// of any expansion produced by zero elimination, not an arithmetic guard.
template <typename FloatingPoint>
constexpr std::size_t expansion_span = std::numeric_limits<FloatingPoint>::max_exponent
    - std::numeric_limits<FloatingPoint>::min_exponent
    + std::numeric_limits<FloatingPoint>::digits;

template <std::size_t N, typename FloatingPoint>
constexpr std::size_t expansion_capacity = N < expansion_span<FloatingPoint>
    ? N : expansion_span<FloatingPoint>;

// Based on "Adaptive Precision Floating-Point Arithmetic and Fast Robust
// Geometric Predicates" by Richard Shewchuk, J. Discrete Comput. Geom.
// (1997) 18: 305. https://doi.org/10.1007/PL00009321

// Use round-to-nearest binary arithmetic without reassociation, excess precision
// or implicit contraction. Products use an explicit FMA for the residual.
// Two-component results store the rounded head first and the exact tail second.
// See Theorem 6, page 6
template
<
    typename FloatingPoint
>
inline std::array<FloatingPoint, 2> fast_two_sum(FloatingPoint const a,
                                              FloatingPoint const b)
{
    FloatingPoint x = a + b;
    FloatingPoint b_virtual = x - a;
    return {{x, b - b_virtual}};
}

// See Theorem 7, page 7 - 8
template
<
    typename FloatingPoint
>
inline std::array<FloatingPoint, 2> two_sum(FloatingPoint const a,
                                         FloatingPoint const b)
{
    FloatingPoint x = a + b;
    FloatingPoint b_virtual = x - a;
    FloatingPoint a_virtual = x - b_virtual;
    FloatingPoint b_roundoff = b - b_virtual;
    FloatingPoint a_roundoff = a - a_virtual;
    FloatingPoint y = a_roundoff + b_roundoff;
    return {{ x,  y }};
}

// See bottom of page 8
template
<
    typename FloatingPoint
>
inline FloatingPoint two_diff_tail(FloatingPoint const a,
                                FloatingPoint const b,
                                FloatingPoint const x)
{
    FloatingPoint b_virtual = a - x;
    FloatingPoint a_virtual = x + b_virtual;
    FloatingPoint b_roundoff = b_virtual - b;
    FloatingPoint a_roundoff = a - a_virtual;
    return a_roundoff + b_roundoff;
}

// see bottom of page 8
template
<
    typename FloatingPoint
>
inline std::array<FloatingPoint, 2> two_diff(FloatingPoint const a,
                                          FloatingPoint const b)
{
    FloatingPoint x = a - b;
    FloatingPoint y = two_diff_tail(a, b, x);
    return {{ x, y }};
}

// see theorem 18, page 19
template
<
    typename FloatingPoint
>
inline FloatingPoint two_product_tail(FloatingPoint const a,
                                   FloatingPoint const b,
                                   FloatingPoint const x)
{
    return std::fma(a, b, -x);
}

// see theorem 18, page 19
template
<
    typename FloatingPoint
>
inline std::array<FloatingPoint, 2> two_product(FloatingPoint const a,
                                             FloatingPoint const b)
{
    FloatingPoint x = a * b;
    FloatingPoint y = two_product_tail(a, b, x);
    return {{ x , y }};
}

// see theorem 13, figure 8. This implementation uses zero elimination as
// suggested on page 17, second to last paragraph. Returns the number of
// non-zero components in the result and writes the result to h.
// the merger into a single sequence g is done implicitly
template
<
    bool Subtract = false,
    typename FloatingPoint,
    std::size_t InSize1,
    std::size_t InSize2,
    std::size_t OutSize
>
inline int fast_expansion_sum_zeroelim(
        std::array<FloatingPoint, InSize1> const& e,
        std::array<FloatingPoint, InSize2> const& f,
        std::array<FloatingPoint, OutSize> & h,
        int m,
        int n)
{
    static_assert(OutSize > 0, "Expansion sum needs room for a zero result");
    BOOST_ASSERT(m >= 0 && n >= 0 && std::size_t(m) <= InSize1
                 && std::size_t(n) <= InSize2
                 && (std::size_t(m + n) <= OutSize || expansion_span<FloatingPoint> <= OutSize));
    auto const second = [&](int i) { return Subtract ? -f[i] : f[i]; };
    if (m == 0 || n == 0)
    {
        int const size = m == 0 ? n : m;
        int used = 0;
        for (int i = 0; i < size; ++i)
        {
            FloatingPoint const term = m == 0 ? second(i) : e[i];
            if (term != 0) h[used++] = term;
        }
        if (used == 0) h[used++] = FloatingPoint(0);
        return used;
    }

    std::array<FloatingPoint, 2> Qh;
    int i_e = 0;
    int i_f = 0;
    int i_h = 0;
    if (std::abs(f[0]) > std::abs(e[0]))
    {
        Qh[0] = e[i_e++];
    }
    else
    {
        Qh[0] = second(i_f++);
    }
    i_h = 0;
    if ((i_e < m) && (i_f < n))
    {
        if (std::abs(f[i_f]) > std::abs(e[i_e]))
        {
            Qh = fast_two_sum(e[i_e++], Qh[0]);
        }
        else
        {
            Qh = fast_two_sum(second(i_f++), Qh[0]);
        }
        if (Qh[1] != 0.0)
        {
            h[i_h++] = Qh[1];
        }
        while ((i_e < m) && (i_f < n))
        {
            if (std::abs(f[i_f]) > std::abs(e[i_e]))
            {
                Qh = two_sum(Qh[0], e[i_e++]);
            }
            else
            {
                Qh = two_sum(Qh[0], second(i_f++));
            }
            if (Qh[1] != 0.0)
            {
                h[i_h++] = Qh[1];
            }
        }
    }
    while (i_e < m)
    {
        Qh = two_sum(Qh[0], e[i_e++]);
        if (Qh[1] != 0.0)
        {
            h[i_h++] = Qh[1];
        }
    }
    while (i_f < n)
    {
        Qh = two_sum(Qh[0], second(i_f++));
        if (Qh[1] != 0.0)
        {
            h[i_h++] = Qh[1];
        }
    }
    if ((Qh[0] != 0.0) || (i_h == 0))
    {
        h[i_h++] = Qh[0];
    }
    return i_h;
}

// see theorem 19, figure 13, page 20 - 21. This implementation uses zero
// elimination as suggested on page 17, second to last paragraph. Returns the
// number of non-zero components in the result and writes the result to h.
template
<
    typename FloatingPoint,
    std::size_t InSize,
    std::size_t OutSize
>
inline int scale_expansion_zeroelim(
        std::array<FloatingPoint, InSize> const& e,
        FloatingPoint const b,
        std::array<FloatingPoint, OutSize> & h,
        int e_non_zeros = InSize)
{
    static_assert(OutSize >= expansion_capacity<2 * InSize, FloatingPoint>,
                  "Expansion scale needs room for the nonoverlapping result");
    std::array<FloatingPoint, 2> Qh = two_product(e[0], b);
    int i_h = 0;
    if (Qh[1] != 0)
    {
        h[i_h++] = Qh[1];
    }
    for (int i_e = 1; i_e < e_non_zeros; i_e++)
    {
        std::array<FloatingPoint, 2> Tt = two_product(e[i_e], b);
        Qh = two_sum(Qh[0], Tt[1]);
        if (Qh[1] != 0)
        {
            h[i_h++] = Qh[1];
        }
        Qh = fast_two_sum(Tt[0], Qh[0]);
        if (Qh[1] != 0)
        {
            h[i_h++] = Qh[1];
        }
    }
    if ((Qh[0] != 0.0) || (i_h == 0))
    {
        h[i_h++] = Qh[0];
    }
    return i_h;
}

// The capacities of the arithmetic results are derived from their operands.
template <std::size_t Capacity, typename FloatingPoint = double>
struct expansion
{
    std::array<FloatingPoint, Capacity> components;
    std::size_t size = 0;

    // Unused components have no value; every read is bounded by size.
    expansion() noexcept {}
    explicit expansion(FloatingPoint value) noexcept : size(1) { components[0] = value; }
    expansion(expansion const& other) noexcept : size(other.size)
    {
        std::copy_n(other.components.begin(), size, components.begin());
    }
    expansion& operator=(expansion const& other) noexcept
    {
        if (this != &other)
        {
            std::copy_n(other.components.begin(), other.size, components.begin());
            size = other.size;
        }
        return *this;
    }
    expansion(expansion&& other) noexcept : expansion(static_cast<expansion const&>(other)) {}
    expansion& operator=(expansion&& other) noexcept
    { return *this = static_cast<expansion const&>(other); }

    int sign() const
    {
        for (std::size_t i = size; i != 0; --i)
        {
            FloatingPoint const term = components[i - 1];
            if (term > 0) return 1;
            if (term < 0) return -1;
        }
        return 0;
    }

    FloatingPoint estimate() const
    {
        return std::accumulate(components.begin(), components.begin() + size, FloatingPoint(0));
    }
};

// These operators have room for every component, so they can write directly
// into the result rather than merging into a scratch buffer and copying back.
template <bool Subtract, std::size_t A, std::size_t B, typename FloatingPoint>
inline auto merge_expansions(expansion<A, FloatingPoint> const& a,
                                               expansion<B, FloatingPoint> const& b)
{
    expansion<expansion_capacity<A + B, FloatingPoint>, FloatingPoint> result;
    result.size = fast_expansion_sum_zeroelim<Subtract>(
        a.components, b.components, result.components, int(a.size), int(b.size));
    return result;
}

// Unroll the two-by-two case. Pad inactive slots at the low end and leave
// zeros in the result until the first variable-length merge or scale.
template <bool Subtract, typename FloatingPoint>
inline expansion<4, FloatingPoint> merge_expansions(expansion<2, FloatingPoint> const& a,
                                           expansion<2, FloatingPoint> const& b)
{
    expansion<4, FloatingPoint> result;
    FloatingPoint const alo = a.size == 2 ? a.components[0] : FloatingPoint(0);
    FloatingPoint const blo = b.size == 2 ? b.components[0] : FloatingPoint(0);
    FloatingPoint const ahi = a.size == 0 ? FloatingPoint(0) : a.components[a.size - 1];
    FloatingPoint const bhi = b.size == 0 ? FloatingPoint(0) : b.components[b.size - 1];
    auto const tails = two_sum(alo, Subtract ? -blo : blo);
    auto const left = two_sum(ahi, tails[0]);
    auto const right = two_sum(left[1], Subtract ? -bhi : bhi);
    auto const heads = two_sum(left[0], right[0]);
    result.components = {{tails[1], right[1], heads[1], heads[0]}};
    result.size = 4;
    return result;
}

template <std::size_t A, std::size_t B, typename FloatingPoint>
inline auto operator+(expansion<A, FloatingPoint> const& a,
                                        expansion<B, FloatingPoint> const& b)
{
    return merge_expansions<false>(a, b);
}

template <std::size_t A, std::size_t B, typename FloatingPoint>
inline auto operator-(expansion<A, FloatingPoint> const& a,
                                        expansion<B, FloatingPoint> const& b)
{
    return merge_expansions<true>(a, b);
}

template <std::size_t N, typename FloatingPoint>
inline auto operator*(expansion<N, FloatingPoint> const& a, FloatingPoint b)
{
    expansion<expansion_capacity<2 * N, FloatingPoint>, FloatingPoint> result;
    if (a.size != 0)
    {
        result.size = scale_expansion_zeroelim(a.components, b, result.components, int(a.size));
    }
    return result;
}

template <typename FloatingPoint>
inline expansion<2, FloatingPoint> operator*(expansion<1, FloatingPoint> const& a,
                                             expansion<1, FloatingPoint> const& b)
{
    expansion<2, FloatingPoint> result;
    if (a.size != 0 && b.size != 0)
    {
        auto const parts = two_product(a.components[0], b.components[0]);
        result.components = {{parts[1], parts[0]}};
        result.size = 2;
    }
    return result;
}

template <std::size_t A, std::size_t B, typename FloatingPoint, std::enable_if_t<(A >= B), int> = 0>
inline auto operator*(expansion<A, FloatingPoint> const& a,
                                            expansion<B, FloatingPoint> const& b)
{
    constexpr std::size_t capacity = expansion_capacity<2 * A * B, FloatingPoint>;
    expansion<capacity, FloatingPoint> result;
    if (a.size == 0 || b.size == 0) return result;

    // After i terms the sum uses at most 2*A*i slots. Alternate the
    // merge buffers so only the final result may need a copy.
    std::array<FloatingPoint, capacity> scratch;
    auto* input = &scratch;
    auto* output = &result.components;
    for (std::size_t i = 0; i < b.size; ++i)
    {
        auto const scaled = a * b.components[i];
        result.size = fast_expansion_sum_zeroelim(
            *input, scaled.components, *output, int(result.size), int(scaled.size));
        std::swap(input, output);
    }
    if (input != &result.components)
    {
        std::copy_n(input->begin(), result.size, result.components.begin());
    }
    return result;
}

template <std::size_t A, std::size_t B, typename FloatingPoint, std::enable_if_t<(A < B), int> = 0>
inline auto operator*(expansion<A, FloatingPoint> const& a,
                                            expansion<B, FloatingPoint> const& b)
{
    return b * a;
}

template <typename FloatingPoint>
inline expansion<2, FloatingPoint> compact_expansion(std::array<FloatingPoint, 2> const& parts)
{
    expansion<2, FloatingPoint> result;
    if (parts[1] != 0) result.components[result.size++] = parts[1];
    if (parts[0] != 0) result.components[result.size++] = parts[0];
    return result;
}

template <typename FloatingPoint>
inline expansion<2, FloatingPoint> expand_difference(FloatingPoint a, FloatingPoint b)
{
    return compact_expansion(two_diff(a, b));
}

}}}} // namespace boost::geometry::detail::precise_math

BOOST_GEOMETRY_DETAIL_PRECISE_FP_END

#endif // BOOST_GEOMETRY_UTIL_DETAIL_EXPANSION_HPP
