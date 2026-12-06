// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_EXPANSION_GEOMETRY_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_EXPANSION_GEOMETRY_HPP

#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <type_traits>
#include <utility>
#include <boost/assert.hpp>

#include <boost/geometry/strategies/cartesian/detail/linear_formula.hpp>
#include <boost/geometry/util/detail/expansion.hpp>
namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

using geometry::detail::precise_math::expansion;

struct expansion_line_ops
{
    static auto subtract(double a, double b)
    { return geometry::detail::precise_math::expand_difference(a, b); }

    static auto product_difference(double a, double b, double c, double d)
    { return expansion<1>(a) * expansion<1>(b) - expansion<1>(c) * expansion<1>(d); }

    template <std::size_t A, std::size_t B, std::size_t C, std::size_t D>
    static auto product_difference(expansion<A> const& a, expansion<B> const& b,
                                   expansion<C> const& c, expansion<D> const& d)
    { return a * b - c * d; }
};

template <typename C>
auto expand_coordinate(C value, std::true_type)
{
    return expansion<1>(static_cast<double>(value));
}

template <typename C>
auto expand_coordinate(C value, std::false_type)
{
    static_assert(std::is_integral<C>::value && sizeof(C) <= sizeof(std::uint64_t),
                  "Only native inputs can be expanded");
    bool const negative = value < 0;
    std::uint64_t const bits = static_cast<std::uint64_t>(value);
    std::uint64_t const magnitude = negative ? std::uint64_t(0) - bits : bits;
    double const sign = negative ? -1.0 : 1.0;
    constexpr int half_bits = std::numeric_limits<std::uint32_t>::digits;
    constexpr double base = double(std::uint64_t{1} << half_bits);
    return geometry::detail::precise_math::compact_expansion(std::array<double, 2>{{
        sign * double(magnitude >> half_bits) * base,
        sign * double(static_cast<std::uint32_t>(magnitude))}});
}

template <typename C>
auto expand_coordinate(C value)
{
    return expand_coordinate(value, std::integral_constant<bool,
        std::numeric_limits<C>::digits <= std::numeric_limits<double>::digits>{});
}

template <typename C>
auto expand_intersection_impl(std::array<C, 8> const& v, std::true_type)
{
    expansion_line_ops const ops;
    return linear_formula::meet(ops, linear_formula::through(ops, v.data(), v.data() + 2),
                                    linear_formula::through(ops, v.data() + 4, v.data() + 6));
}

template <typename C>
auto expand_intersection_impl(std::array<C, 8> const& v, std::false_type)
{
    struct ops_type : expansion_line_ops
    {
        static auto subtract(expansion<2> const& a, expansion<2> const& b)
        { return a - b; }
    };
    std::array<expansion<2>, 8> p;
    std::transform(v.begin(), v.end(), p.begin(), [](C x) { return expand_coordinate(x); });
    return linear_formula::meet(ops_type{}, linear_formula::through(ops_type{}, p.data(), p.data() + 2),
                                           linear_formula::through(ops_type{}, p.data() + 4, p.data() + 6));
}

template <typename C>
auto expand_intersection(std::array<C, 8> const& v)
{
    return expand_intersection_impl(v, std::integral_constant<bool,
        std::numeric_limits<C>::digits <= std::numeric_limits<double>::digits>{});
}

template <typename C>
using expanded_intersection_for = decltype(expand_intersection(std::declval<std::array<C, 8> const&>()));

template <typename C>
auto expand_coordinates(C x, C y)
{
    using scalar = decltype(expand_coordinate(x));
    return linear_formula::projective_point<scalar, expansion<1>>{
        expand_coordinate(x), expand_coordinate(y), expansion<1>(1)};
}

template <typename To, typename From>
void copy_expanded_point(To& to, From const& from)
{
    auto const copy = [](auto& out, auto const& in)
    {
        BOOST_ASSERT(in.size <= out.components.size());
        std::copy_n(in.components.begin(), in.size, out.components.begin());
        out.size = in.size;
    };
    copy(to.x, from.x);
    copy(to.y, from.y);
    copy(to.w, from.w);
}

template <typename A, typename B>
auto expand_midpoint(A const& a, B const& b)
{
    auto const x = a.x * b.w + b.x * a.w;
    auto const y = a.y * b.w + b.y * a.w;
    auto const w = (a.w * b.w) * 2.0;
    return linear_formula::projective_point<std::decay_t<decltype(x)>, std::decay_t<decltype(w)>>{x, y, w};
}

template <typename A, typename B>
int compare_expanded_coordinate(A const& a, B const& b, std::size_t d)
{
    return ((d == 0 ? a.x : a.y) * b.w - (d == 0 ? b.x : b.y) * a.w).sign()
        * a.w.sign() * b.w.sign();
}

template <typename A, typename B, typename C>
int expanded_orientation(A const& a, B const& b, C const& c)
{
    return (a.x * (b.y * c.w - c.y * b.w) + a.y * (c.x * b.w - b.x * c.w)
          + a.w * (b.x * c.y - c.x * b.y)).sign() * a.w.sign() * b.w.sign() * c.w.sign();
}

}}}}}

#endif
