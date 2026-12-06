// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#include <cmath>
#include <cstdint>
#include <iterator>
#include <limits>
#include <vector>

#include <boost/core/lightweight_test.hpp>
#include <boost/geometry.hpp>
#include <boost/geometry/strategies/relate/cartesian_exact.hpp>

#include <test_geometries/copy_on_dereference_geometries.hpp>
#include <expectation_limits.hpp>

namespace bg = boost::geometry;
namespace ex = bg::strategies::detail::exact_cartesian;

void check_float_output()
{
    using point = bg::model::d2::point_xy<double>;
    using segment = bg::model::segment<point>;
    using float_point = bg::model::d2::point_xy<float>;
    double const midpoint = 1 + std::ldexp(1.0, -24);
    segment const horizontal{{0, 0}, {2, 0}};
    std::vector<float_point> direct;
    bg::strategies::relate::cartesian_exact<double> const exact;
    // This point is just above the binary32 midpoint. Narrow output still
    // must be rounded directly, without rounding to double first.
    segment const crossing{{midpoint, -1}, {std::nextafter(midpoint, 2.0), 3}};
    BOOST_TEST(bg::intersection(horizontal, crossing, direct, exact));
    if (BOOST_TEST_EQ(direct.size(), 1u))
        BOOST_TEST_EQ(direct.front().x(), std::nextafter(1.0f, 2.0f));

    for (float limit : {-(std::numeric_limits<float>::max)(), (std::numeric_limits<float>::max)()})
    {
        segment const vertical{{limit, -1}, {limit, 1}};
        segment const horizontal{{double(limit) - std::ldexp(1.0, 110), 0},
                                 {double(limit) + std::ldexp(1.0, 110), 0}};
        direct.clear();
        BOOST_TEST(bg::intersection(horizontal, vertical, direct, exact));
        if (BOOST_TEST_EQ(direct.size(), 1u))
            BOOST_TEST_EQ(direct.front().x(), limit);
    }
}

void check_segment_provenance()
{
    using point = bg::model::d2::point_xy<double>;
    using segment = bg::model::segment<point>;
    using box = bg::model::box<point>;
    using types = ex::operation_types<double, segment, box>;
    using line = typename ex::working_geometry_models<types>::line;

    segment const source{{0, 0}, {9, 3}};
    box const outer{{1, -1}, {8, 4}};
    box const inner{{2, -1}, {7, 4}};
    box const one_side{{0, -1}, {7, 4}};
    ex::geometry_context<types> context;
    ex::bound_strategy<types> const exact(context);

    auto const clip = [&](auto const& input, box const& window)
    {
        using vertex = bg::point_type_t<line>;
        auto const clipping = exact.template clip<box, vertex>(window);
        std::vector<line> result;
        bg::detail::intersection::clip_range_with_box<line>(
            input, std::back_inserter(result), clipping);
        return result;
    };
    auto const verify = [&](line const& output, box const& window, int x0, int x1)
    {
        if (!BOOST_TEST_EQ(output.size(), 2u))
            return;
        ex::original_edge const support{context.register_range(source), 0};
        BOOST_TEST(output.incoming[1] == support);
        int const xs[] = {x0, x1};
        for (std::size_t i = 0; i < 2; ++i)
        {
            auto const& vertex = output[i];
            if (!BOOST_TEST(!vertex.is_native()))
                continue;
            BOOST_TEST(vertex.record().context == &context);
            BOOST_TEST(vertex.record().supports[0] == support);
            BOOST_TEST_EQ(vertex.record().supports[1].range, context.register_range(window));
            BOOST_TEST_EQ(vertex.record().supports[1].segment, i == 0 ? 0u : 2u);
            auto const h = vertex.expanded();
            BOOST_TEST_EQ((h.x - h.w * double(xs[i])).sign(), 0);
            BOOST_TEST_EQ((h.y * 3.0 - h.x).sign(), 0);
            BOOST_TEST(within_ulp_steps(double(xs[i]), vertex.approximation(0).value, 4));
            BOOST_TEST(within_ulp_steps(double(xs[i]) / 3, vertex.approximation(1).value, 4));
        }
    };

    auto const first = clip(source, outer);
    if (!BOOST_TEST_EQ(first.size(), 1u))
        return;
    verify(first.front(), outer, 1, 8);
    if (!BOOST_TEST_EQ(first.front().size(), 2u))
        return;

    // Intersections at x=2 and x=7 must use the native segment, not the
    // already clipped endpoints or their rounded double coordinates.
    auto const second = clip(first.front(), inner);
    if (BOOST_TEST_EQ(second.size(), 1u))
        verify(second.front(), inner, 2, 7);

    // An endpoint that is still inside retains its exact value and supports.
    auto const third = clip(first.front(), one_side);
    if (BOOST_TEST_EQ(third.size(), 1u) && BOOST_TEST_EQ(third.front().size(), 2u))
    {
        auto const& output = third.front();
        auto const& retained = first.front().front();
        if (BOOST_TEST(!output.front().is_native()) && BOOST_TEST(!retained.is_native()))
        {
            BOOST_TEST(output.front().record().supports == retained.record().supports);
            BOOST_TEST(ex::static_equal_points(output.front(), retained));
        }
        BOOST_TEST(within_ulp_steps(1.0 / 3, output.front().approximation(1).value, 4));
        BOOST_TEST(within_ulp_steps(7.0 / 3, output.back().approximation(1).value, 4));
    }
}

int main()
{
    check_float_output();
    using point = bg::model::d2::point_xy<double>;
    using box = bg::model::box<point>;
    using line = bg::model::linestring<point>;
    using polygon = bg::model::polygon<point>;
    bg::strategies::relate::cartesian_exact<double> const exact;
    check_segment_provenance();

    box const window{{1, -1}, {2, 2}};
    line const a{{0, 0}, {3, 1}};
    std::vector<line> lines;
    BOOST_TEST(bg::intersection(a, window, lines, exact));
    if (BOOST_TEST_EQ(lines.size(), 1u) && BOOST_TEST_EQ(lines.front().size(), 2u))
    {
        BOOST_TEST(within_ulp_steps(1.0, lines.front().front().x(), 4));
        BOOST_TEST(within_ulp_steps(1.0 / 3, lines.front().front().y(), 4));
        BOOST_TEST(within_ulp_steps(2.0, lines.front().back().x(), 4));
        BOOST_TEST(within_ulp_steps(2.0 / 3, lines.front().back().y(), 4));
    }
    bg::model::segment<point> const segment{a.front(), a.back()};
    lines.clear();
    bg::intersection(segment, window, lines, exact);
    if (BOOST_TEST_EQ(lines.size(), 1u) && BOOST_TEST_EQ(lines.front().size(), 2u))
        BOOST_TEST(within_ulp_steps(2.0 / 3, lines.front().back().y(), 4));

    linestring_copy_on_dereference<point> by_value;
    by_value.push_back(a.front());
    by_value.push_back(a.back());
    lines.clear();
    BOOST_TEST(bg::intersection(by_value, window, lines, exact));
    if (BOOST_TEST_EQ(lines.size(), 1u) && BOOST_TEST_EQ(lines.front().size(), 2u))
    {
        BOOST_TEST(within_ulp_steps(1.0 / 3, lines.front().front().y(), 4));
        BOOST_TEST(within_ulp_steps(2.0 / 3, lines.front().back().y(), 4));
    }

    bg::model::multi_linestring<line> const multi{a, line{{3, 2}, {0, 1}}};
    lines.clear();
    BOOST_TEST(bg::intersection(multi, window, lines, exact));
    if (BOOST_TEST_EQ(lines.size(), 2u)
        && BOOST_TEST_EQ(lines[0].size(), 2u) && BOOST_TEST_EQ(lines[1].size(), 2u))
    {
        BOOST_TEST(within_ulp_steps(1.0 / 3, lines[0].front().y(), 4));
        BOOST_TEST(within_ulp_steps(5.0 / 3, lines[1].front().y(), 4));
        BOOST_TEST(within_ulp_steps(4.0 / 3, lines[1].back().y(), 4));
    }

    polygon p;
    bg::read_wkt("POLYGON((0 0,0 3,3 3,3 0,0 0))", p);
    BOOST_TEST_EQ(bg::relation(window, p, exact).str(), "212101212");
    std::vector<polygon> polygons;
    bg::intersection(p, window, polygons, exact);
    if (BOOST_TEST_EQ(polygons.size(), 1u))
        BOOST_TEST_EQ(bg::area(polygons.front()), 2.);

    using signed_point = bg::model::d2::point_xy<std::int32_t>;
    using unsigned_point = bg::model::d2::point_xy<std::uint32_t>;
    using wide_point = bg::model::d2::point_xy<std::int64_t>;
    bg::model::box<signed_point> const left{{-5, -1}, {2, 4}};
    bg::model::box<unsigned_point> const right{{1, 2}, {3, 5}};
    bg::model::box<wide_point> out;
    bg::strategies::relate::cartesian_exact<std::int64_t> const wide;
    BOOST_TEST(bg::intersection(left, right, out, wide));
    BOOST_TEST_EQ((bg::get<0, 0>(out)), 1);
    BOOST_TEST_EQ((bg::get<0, 1>(out)), 2);
    BOOST_TEST_EQ((bg::get<1, 0>(out)), 2);
    BOOST_TEST_EQ((bg::get<1, 1>(out)), 4);
    return boost::report_errors();
}
