// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_TEST_CHECK_ROUNDED_OUTPUT_HPP
#define BOOST_GEOMETRY_TEST_CHECK_ROUNDED_OUTPUT_HPP

#include <type_traits>
#include <algorithms/check_validity.hpp>
#include <boost/geometry/strategies/detail/cartesian_exact_default.hpp>

template <typename A, typename B, typename Multi, typename Operation>
bool check_rounded_output(A const&, B const&, Multi const&, Operation const&, std::false_type)
{
    return false;
}

template <typename A, typename B, typename Multi, typename Operation>
bool check_rounded_output(A const& a, B const& b, Multi const& rounded,
                          Operation const& operation, std::true_type)
{
    using T = bg::coordinate_type_t<Multi>;
    using rational = boost::multiprecision::cpp_rational;
    using point = bg::model::d2::point_xy<rational>;
    using polygon = bg::model::polygon<point, bg::point_order<Multi>::value == bg::clockwise,
        bg::closure<Multi>::value == bg::closed>;
    using strategy = typename bg::detail::cartesian_exact_default::pair<A, B>::strategy;
    strategy const exact;
    return exact.with_operands(exact, a, b, [&](auto const& first, auto const& second, auto const& bound)
    {
        using access = decltype(bound.output());
        typename access::template working_type<Multi> implicit;
        operation(first, second, implicit, bound);
        if (implicit.size() != rounded.size())
            return false;

        auto const lift = [](auto const& expansion)
        {
            rational sum = 0;
            for (std::size_t i = 0; i < expansion.size; ++i)
                sum += expansion.components[i];
            return sum;
        };
        auto const convert = [&](auto const& ring, auto const& emitted, auto& result)
        {
            if (ring.size() != emitted.size())
                return false;
            for (std::size_t i = 0; i < ring.size(); ++i)
            {
                auto const h = ring[i].expanded();
                rational const w = lift(h.w);
                rational const x = lift(h.x) / w, y = lift(h.y) / w;
                if (x.template convert_to<T>() != bg::get<0>(emitted[i])
                 || y.template convert_to<T>() != bg::get<1>(emitted[i]))
                    return false;
                result.emplace_back(x, y);
            }
            return true;
        };
        bg::model::multi_polygon<polygon> unrounded;
        for (std::size_t i = 0; i < implicit.size(); ++i)
        {
            auto const& p = implicit[i];
            auto const& emitted = rounded[i];
            unrounded.emplace_back();
            if (p.inners().size() != emitted.inners().size()
             || !convert(p.outer(), emitted.outer(), unrounded.back().outer()))
                return false;
            for (std::size_t j = 0; j < p.inners().size(); ++j)
            {
                unrounded.back().inners().emplace_back();
                if (!convert(p.inners()[j], emitted.inners()[j], unrounded.back().inners().back()))
                    return false;
            }
        }
        return bg::is_valid(unrounded, bg::strategies::relate::cartesian<rational>{});
    });
}

template <typename A, typename B, typename Multi, typename Operation>
bool check_rounded_output(A const& a, B const& b, Multi const& rounded, Operation const& operation)
{
    using enabled = std::integral_constant<bool,
        bg::detail::cartesian_exact_default::pair<A, B>::value
        && std::is_same<bg::tag_t<Multi>, bg::multi_polygon_tag>::value>;
    return check_rounded_output(a, b, rounded, operation, enabled{});
}

#endif
