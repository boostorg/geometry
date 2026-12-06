// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#include <cmath>
#include <cstdint>
#include <algorithm>
#include <array>
#include <vector>

#include <boost/core/lightweight_test.hpp>
#include <boost/geometry/algorithms/area.hpp>
#include <boost/geometry/algorithms/correct.hpp>
#include <boost/geometry/algorithms/covered_by.hpp>
#include <boost/geometry/algorithms/difference.hpp>
#include <boost/geometry/algorithms/equals.hpp>
#include <boost/geometry/algorithms/detail/overlay/graph/compare_continuations.hpp>
#include <boost/geometry/algorithms/intersection.hpp>
#include <boost/geometry/algorithms/is_valid.hpp>
#include <boost/geometry/algorithms/num_interior_rings.hpp>
#include <boost/geometry/algorithms/relation.hpp>
#include <boost/geometry/algorithms/relate.hpp>
#include <boost/geometry/algorithms/sym_difference.hpp>
#include <boost/geometry/algorithms/union.hpp>
#include <boost/geometry/geometries/multi_linestring.hpp>
#include <boost/geometry/geometries/multi_polygon.hpp>
#include <boost/geometry/geometries/point_xy.hpp>
#include <boost/geometry/geometries/polygon.hpp>
#include <boost/geometry/geometries/ring.hpp>
#include <boost/geometry/io/wkt/read.hpp>
#include <boost/geometry/strategies/relate/cartesian_exact.hpp>
#include <expectation_limits.hpp>

namespace bg = boost::geometry;

template <typename Polygon>
auto area(std::vector<Polygon> const& polygons)
{
    using number = bg::coordinate_type_t<Polygon>;
    number total = 0;
    for (auto const& polygon : polygons)
    {
        total += bg::area(polygon);
    }
    return total;
}

void crossing()
{
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point>;
    polygon a, b;
    bg::read_wkt("POLYGON((0 0,0 2,3 2,3 0,0 0))", a);
    bg::read_wkt("POLYGON((1 1,4 2,4 -1,1 1))", b);
    bg::strategies::relate::cartesian_exact<double> const exact;

    std::vector<polygon> out;
    BOOST_TEST(bg::intersection(a, b, out, exact));
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST(std::abs(area(out) - 23. / 12) < 1e-13);
    out.clear();
    bg::union_(a, b, out, exact);
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST(std::abs(area(out) - 103. / 12) < 1e-13);
    out.clear();
    bg::difference(a, b, out, exact);
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST(std::abs(area(out) - 49. / 12) < 1e-13);
    out.clear();
    bg::sym_difference(a, b, out, exact);
    BOOST_TEST_EQ(out.size(), 2u);
    BOOST_TEST(std::abs(area(out) - 20. / 3) < 1e-13);
    BOOST_TEST_EQ(bg::relation(a, b, exact).str(), "212101212");
    BOOST_TEST(bg::relate(a, b, bg::de9im::mask("T*T***T**"), exact));
}

void crossing_and_shared_edge()
{
    using polygon = bg::model::polygon<bg::model::d2::point_xy<double>>;
    polygon a, b;
    bg::read_wkt("POLYGON((0 0,0 6,6 6,6 0,0 0))", a);
    bg::read_wkt("POLYGON((-2 -2,-2 0,2 0,2 3,8 3,8 -2,-2 -2))", b);
    bg::strategies::relate::cartesian_exact<double> const exact;
    BOOST_TEST_EQ(bg::relation(a, b).str(), "212111212");

    // Exercise both discovery orders: the crossing alone cannot set B/B to 0.
    for (std::size_t i = 0; i + 1 < a.outer().size(); ++i)
    {
        BOOST_TEST_EQ(bg::relation(a, b, exact).str(), "212111212");
        BOOST_TEST_EQ(bg::relation(b, a, exact).str(), "212111212");
        BOOST_TEST(bg::relate(a, b, bg::de9im::mask("****1****"), exact));
        BOOST_TEST(!bg::relate(a, b, bg::de9im::mask("****0****"), exact));
        std::rotate(a.outer().begin(), a.outer().begin() + 1, a.outer().end() - 1);
        a.outer().back() = a.outer().front();
    }
}

void shared_edge()
{
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point>;
    using open_ccw_polygon = bg::model::polygon<point, false, false>;
    polygon a;
    open_ccw_polygon b;
    bg::read_wkt("POLYGON((0 0,0 4,4 4,4 0,0 0),(1 1,3 1,3 3,1 3,1 1))", a);
    bg::read_wkt("POLYGON((4 1,5 1,5 3,4 3,4 2))", b);
    bg::strategies::relate::cartesian_exact<double> const exact;
    BOOST_TEST_EQ(bg::relation(a, b, exact).str(), "FF2F11212");

    std::vector<polygon> out;
    bg::intersection(a, b, out, exact);
    BOOST_TEST(out.empty());
    bg::difference(a, open_ccw_polygon{}, out, exact);
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST_EQ(area(out), 12.);
    if (!out.empty()) BOOST_TEST_EQ(out.front().inners().size(), 1u);
    out.clear();
    bg::difference(a, b, out, exact);
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST_EQ(area(out), 12.);
    if (!out.empty()) BOOST_TEST_EQ(out.front().inners().size(), 1u);
    out.clear();
    bg::union_(a, b, out, exact);
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST_EQ(area(out), 14.);
    if (!out.empty()) BOOST_TEST_EQ(out.front().inners().size(), 1u);
    out.clear();
    bg::sym_difference(a, b, out, exact);
    BOOST_TEST_EQ(out.size(), 1u);
    BOOST_TEST_EQ(area(out), 14.);
    if (!out.empty()) BOOST_TEST_EQ(out.front().inners().size(), 1u);
}

void linear_and_point()
{
    using point = bg::model::d2::point_xy<double>;
    using line = bg::model::linestring<point>;
    using polygon = bg::model::polygon<point>;
    bg::strategies::relate::cartesian_exact<double> const exact;
    line const a{{0, 0}, {1, 1}}, b{{0, 1}, {1, -1}};

    BOOST_TEST_EQ(bg::relation(a, b, exact).str(), "0F1FF0102");
    std::vector<point> points;
    auto const check_crossing = [&]
    {
        if (BOOST_TEST_EQ(points.size(), 1u))
        {
            BOOST_TEST(within_ulp_steps(1.0 / 3, points.front().x(), 4));
            BOOST_TEST(within_ulp_steps(1.0 / 3, points.front().y(), 4));
        }
        points.clear();
    };
    bg::intersection(a, b, points, exact);
    check_crossing();

    bg::model::segment<point> const first{a.front(), a.back()}, second{b.front(), b.back()};
    bg::intersection(first, second, points, exact);
    check_crossing();

    polygon area;
    bg::read_wkt("POLYGON((0 0,0 2,3 2,3 0,0 0))", area);
    line const across{{-1, 1}, {4, 1}};
    BOOST_TEST_EQ(bg::relation(across, area, exact).str(), "101FF0212");
    std::vector<line> lines;
    bg::intersection(across, area, lines, exact);
    if (BOOST_TEST_EQ(lines.size(), 1u) && BOOST_TEST_EQ(lines.front().size(), 2u))
    {
        BOOST_TEST_EQ(lines.front().front().x(), 0.);
        BOOST_TEST_EQ(lines.front().back().x(), 3.);
    }

    lines.clear();
    line const overlap{{0.25, 0.25}, {0.75, 0.75}};
    bg::difference(a, overlap, lines, exact);
    BOOST_TEST_EQ(lines.size(), 2u);
    lines.clear();
    bg::union_(a, overlap, lines, exact);
    BOOST_TEST_EQ(lines.size(), 1u);
    lines.clear();
    bg::sym_difference(a, overlap, lines, exact);
    BOOST_TEST_EQ(lines.size(), 2u);

    using multi_point = bg::model::multi_point<point>;
    multi_point const p{{0, 0}, {1, 1}}, q{{1, 1}, {2, 2}};
    auto const check_points = [&](multi_point const& expected)
    {
        multi_point actual;
        actual.assign(points.begin(), points.end());
        BOOST_TEST_EQ(actual.size(), expected.size());
        BOOST_TEST(bg::equals(actual, expected, exact));
        points.clear();
    };
    BOOST_TEST_EQ(bg::relation(p, q, exact).str(), "0F0FFF0F2");
    bg::intersection(p, q, points, exact);
    check_points({{1, 1}});
    bg::union_(p, q, points, exact);
    check_points({{0, 0}, {1, 1}, {2, 2}});
    bg::difference(p, q, points, exact);
    check_points({{0, 0}});
    bg::sym_difference(p, q, points, exact);
    check_points({{0, 0}, {2, 2}});

    bg::model::multi_polygon<polygon> polygons;
    polygons.push_back(area);
    BOOST_TEST_EQ(bg::relation(p, polygons, exact).str(), "00FFFF212");
    bg::intersection(p, polygons, points, exact);
    check_points(p);

    bg::intersection(p, a, points, exact);
    check_points(p);
}

void two_turns_one_rounded_point()
{
    using point = bg::model::d2::point_xy<double>;
    using line = bg::model::linestring<point>;
    using polygon = bg::model::polygon<point>;
    auto const next = std::nextafter(1., 2.);
    line const probe{{1, 0}, {2, 0}};
    polygon sliver;
    bg::exterior_ring(sliver).assign({{1, -2}, {1, 1}, {next, -2}, {1, -2}});
    bg::strategies::relate::cartesian_exact<double> const exact;
    BOOST_TEST_EQ(bg::relation(probe, sliver, exact).str(), "101F00212");
    exact.with_operands(exact, probe, sliver, [](auto const& a, auto const& b, auto const& bound)
    {
        using access = decltype(bound.output());
        typename access::template working_type<std::vector<line>> working;
        bg::intersection(a, b, working, bound);
        if (BOOST_TEST_EQ(working.size(), 1u) && BOOST_TEST_EQ(working.front().size(), 2u))
        {
            auto const& output = working.front();
            namespace ex = bg::strategies::detail::exact_cartesian;
            BOOST_TEST_EQ(ex::static_compare_coordinate<0>(output.front(), output.back()), -1);
        }
    });
    std::vector<line> result;
    bg::intersection(probe, sliver, result, exact);
    if (BOOST_TEST_EQ(result.size(), 1u) && BOOST_TEST_EQ(result.front().size(), 2u))
    {
        BOOST_TEST_EQ(bg::get<0>(result.front().front()), 1.);
        BOOST_TEST(within_ulp_steps(1., result.front().back().x(), 4));
    }
}

void tangent_component_on_shared_edge()
{
    using polygon = bg::model::polygon<bg::model::d2::point_xy<double>>;
    bg::model::multi_polygon<polygon> a;
    polygon b;
    bg::read_wkt("MULTIPOLYGON(((0 0,0 6,6 6,6 0,0 0)),((6 3,8 4,8 2,6 3)))", a);
    bg::read_wkt("POLYGON((6 1,6 5,9 5,9 1,6 1))", b);
    bg::strategies::relate::cartesian_exact<double> const exact;
    using multi_polygon = bg::model::multi_polygon<polygon>;
    multi_polygon result, expected;
    auto const check = [&](char const* wkt)
    {
        bg::read_wkt(wkt, expected);
        BOOST_TEST(bg::is_valid(result));
        BOOST_TEST(bg::relate(result, expected, bg::de9im::mask("T*F**FFF*"), exact));
        result.clear();
        expected.clear();
    };
    bg::union_(a, b, result, exact);
    check("MULTIPOLYGON(((0 0,0 6,6 6,6 5,9 5,9 1,6 1,6 0,0 0)))");
    bg::difference(b, a, result, exact);
    check("MULTIPOLYGON(((6 1,6 5,9 5,9 1,6 1),(6 3,8 2,8 4,6 3)))");
    bg::sym_difference(a, b, result, exact);
    BOOST_TEST_EQ(result.size(), 1u);
    if (!result.empty()) BOOST_TEST_EQ(result.front().inners().size(), 1u);
    check("MULTIPOLYGON(((0 0,0 6,6 6,6 5,9 5,9 1,6 1,6 0,0 0),(6 3,8 2,8 4,6 3)))");
}

void innermost_parent()
{
    using polygon = bg::model::polygon<bg::model::d2::point_xy<double>>;
    using multi_polygon = bg::model::multi_polygon<polygon>;
    bg::strategies::relate::cartesian_exact<double> const exact;
    multi_polygon a, expected;
    polygon b;
    bg::read_wkt("MULTIPOLYGON(((0 0,0 20,20 20,20 0,0 0),(2 2,18 2,18 18,2 18,2 2)),"
                 "((4 4,4 16,16 16,16 4,4 4)))", a);
    bg::read_wkt("POLYGON((6 6,6 8,8 8,8 6,6 6))", b);
    bg::read_wkt("MULTIPOLYGON(((0 0,0 20,20 20,20 0,0 0),(2 2,18 2,18 18,2 18,2 2)),"
                 "((4 4,4 16,16 16,16 4,4 4),(6 6,8 6,8 8,6 8,6 6)))", expected);

    // Both shells contain the new hole. Try both candidate orders.
    for (int order = 0; order != 2; ++order)
    {
        multi_polygon result;
        bg::difference(a, b, result, exact);
        BOOST_TEST(bg::is_valid(result));
        BOOST_TEST(bg::relate(result, expected, bg::de9im::mask("T*F**FFF*"), exact));
        if (BOOST_TEST_EQ(result.size(), 2u))
        {
            for (auto const& component : result)
            {
                if (!BOOST_TEST_EQ(component.inners().size(), 1u))
                    continue;
                auto const is_island = bg::equals(component.outer(), expected.back().outer(), exact);
                BOOST_TEST_EQ(bg::area(component), is_island ? 140. : 144.);
            }
        }
        std::swap(a.front(), a.back());
    }
}

void island_between_touching_subtractors()
{
    using polygon = bg::model::polygon<bg::model::d2::point_xy<int>>;
    polygon a;
    bg::model::multi_polygon<polygon> b, result;
    bg::read_wkt("POLYGON((-1 -1,-1 9,9 9,9 -1,-1 -1))", a);
    bg::read_wkt("MULTIPOLYGON(((0 1,0 2,1 2,1 1,0 1)),"
                 "((5 0,1 0,1 1,4 1,4 2,1 2,1 3,5 3,5 0)))", b);

    // #1178: The surround and island must be separate components even
    // though the two inputs have no boundary intersections.
    bg::difference(a, b, result, bg::strategies::relate::cartesian_exact<int>{});
    BOOST_TEST_EQ(result.size(), 2u);
    BOOST_TEST(bg::is_valid(result));
    std::size_t islands = 0, surrounds = 0;
    for (auto const& p : result)
    {
        auto const holes = p.inners().size();
        auto const component_area = bg::area(p);
        islands += holes == 0 && component_area == 3;
        surrounds += holes == 1 && component_area == 87;
    }
    BOOST_TEST_EQ(islands, 1u);
    BOOST_TEST_EQ(surrounds, 1u);
}

void subdivided_shared_run()
{
    using polygon = bg::model::polygon<bg::model::d2::point_xy<double>>;
    using result_type = bg::model::multi_polygon<polygon>;
    bg::strategies::relate::cartesian_exact<double> const exact;

    for (bool subdivide : {false, true})
    {
        polygon a, b;
        bg::read_wkt(subdivide ? "POLYGON((0 -3,0 0,3 0,5 0,6 0,7 0,7 2,11 2,11 -3,8 -3,0 -3))"
                              : "POLYGON((0 -3,0 0,7 0,7 2,11 2,11 -3,0 -3))", a);
        bg::read_wkt(subdivide ? "POLYGON((4 -3,4 0,6 0,8 0,9 0,9 3,13 3,13 -3,10 -3,4 -3))"
                              : "POLYGON((4 -3,4 0,9 0,9 3,13 3,13 -3,4 -3))", b);
        for (unsigned rotation = 0; rotation != 3; ++rotation)
        {
            result_type result;
            auto const check = [&](char const* wkt)
            {
                result_type expected;
                bg::read_wkt(wkt, expected);
                BOOST_TEST(bg::is_valid(result));
                BOOST_TEST(bg::relate(result, expected, bg::de9im::mask("T*F**FFF*")));
                result.clear();
            };

            bg::union_(a, b, result, exact);
            check("MULTIPOLYGON(((0 -3,0 0,7 0,7 2,9 2,9 3,13 3,13 -3,0 -3)))");
            bg::intersection(b, a, result, exact);
            check("MULTIPOLYGON(((4 -3,4 0,9 0,9 2,11 2,11 -3,4 -3)))");
            bg::difference(a, b, result, exact);
            check("MULTIPOLYGON(((0 -3,0 0,4 0,4 -3,0 -3)),((7 0,7 2,9 2,9 0,7 0)))");
            bg::sym_difference(a, b, result, exact);
            check("MULTIPOLYGON(((0 -3,0 0,4 0,4 -3,0 -3)),((7 0,7 2,9 2,9 0,7 0)),"
                  "((9 2,9 3,13 3,13 -3,11 -3,11 2,9 2)))");
            auto& ring = bg::exterior_ring(a);
            std::rotate(ring.begin(), ring.begin() + 2, ring.end() - 1);
            ring.back() = ring.front();
        }
    }
}

void earlier_shared_run_event()
{
    namespace overlay = bg::detail::overlay;
    using polygon = bg::model::polygon<bg::model::d2::point_xy<double>>;
    polygon a, b;
    bg::read_wkt("POLYGON((0 -3,0 0,2 0,4 0,10 0,10 -3,0 -3))", a);
    bg::read_wkt("POLYGON((-2 -4,-2 0,1 0,6 0,8 0,12 0,12 -4,-2 -4))", b);
    bg::strategies::relate::cartesian_exact<double> const exact;
    exact.with_operands(exact, a, b, [](auto const& first, auto const& second, auto const& strategy)
    {
        using point = typename std::decay_t<decltype(strategy)>::template intersection_point_type<void>;
        using ratio = typename std::decay_t<decltype(strategy)>::segment_position_type;
        std::array<overlay::traversal_turn_info<point, ratio, int, true>, 3> turns;
        turns[0].point = point::borrow(first.outer()[1]);
        turns[1].point = point::borrow(first.outer()[3]);
        turns[2].point = point::borrow(second.outer()[4]);
        auto& a_op = turns[0].operations[0];
        auto& b_op = turns[0].operations[1];
        a_op.seg_id = {0, -1, -1, 1};
        b_op.seg_id = {1, -1, -1, 1};
        a_op.enriched.travels_to_ip_index = 1;
        b_op.enriched.travels_to_ip_index = 2;
        a_op.enriched.travels_to_vertex_index = 2;
        b_op.enriched.travels_to_vertex_index = 3;

        // The turn at x=4 is inside the second path's (1,6) segment. Its
        // next recorded turn is x=8, but it must see x=4 first as well.
        BOOST_TEST((overlay::compare_continuations<overlay::operation_union, false, false>(
            first, second, turns, strategy, {0, 0}, {0, 1}) == overlay::continuation_order::first));
        BOOST_TEST((overlay::compare_continuations<overlay::operation_intersection, false, false>(
            first, second, turns, strategy, {0, 1}, {0, 0}) == overlay::continuation_order::second));
    });
}

void wide_integer_input()
{
    using integer = std::int64_t;
    using polygon = bg::model::polygon<bg::model::d2::point_xy<integer>>;
    integer const x = (integer(1) << 60) - 1;
    polygon a, b;
    a.outer() = {{x, 0}, {x, 2}, {x + 3, 2}, {x + 3, 0}, {x, 0}};
    b.outer() = {{x + 1, 1}, {x + 4, 2}, {x + 4, -1}, {x + 1, 1}};
    bg::strategies::relate::cartesian_exact<integer> const exact;

    BOOST_TEST_EQ(bg::relation(a, b, exact).str(), "212101212");
    // Inspect the polygon counts before native output rounds the large x
    // coordinates onto one another.
    exact.with_operands(exact, a, b, [x](auto const& first, auto const& second, auto const& strategy)
    {
        using access = decltype(strategy.output());
        typename access::template working_type<std::vector<polygon>> result;
        bg::sym_difference(first, second, result, strategy);
        BOOST_TEST_EQ(result.size(), 2u);
        // Both components reach the same exact crossing (x+3, 5/3).
        auto const x_crossing = bg::strategies::detail::exact_cartesian::expand_coordinate(x + 3);
        for (auto const& component : result)
        {
            auto const& ring = component.outer();
            BOOST_TEST(std::any_of(ring.begin(), ring.end(), [&](auto const& p)
            {
                auto const h = p.expanded();
                return (h.x - x_crossing * h.w).sign() == 0
                    && (h.y * 3.0 - h.w * 5.0).sign() == 0;
            }));
        }
    });
}

void pointer_ring()
{
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point>;
    point vertices[] = {{0, 0}, {0, 2}, {2, 2}, {2, 0}, {0, 0}};
    bg::model::ring<point*> ring;
    for (auto& p : vertices)
        ring.push_back(&p);

    polygon other;
    bg::read_wkt("POLYGON((1 1,1 3,3 3,3 1,1 1))", other);
    std::vector<polygon> result;
    BOOST_TEST(bg::intersection(ring, other, result));
    BOOST_TEST_EQ(result.size(), 1u);
    BOOST_TEST_EQ(area(result), 1.0);
    BOOST_TEST_EQ(bg::relation(ring, other).str(), "212101212");
}

void reported_overlay_failures()
{
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point>;
    using multi_polygon = bg::model::multi_polygon<polygon>;
    using line = bg::model::linestring<point>;
    using multi_line = bg::model::multi_linestring<line>;
    bg::strategies::relate::cartesian_exact<double> const exact;
    polygon a, b;
    multi_polygon result;

    // #1530: the union used to be empty.
    bg::read_wkt("POLYGON((547.0194 1164.9817,623.376 1088.6251,"
                 "543.6382 1161.6005,547.0194 1164.9817))", a);
    bg::read_wkt("POLYGON((547.2261 1164.775,543.2119 1160.7608,"
                 "543.2119 1168.7892,547.2261 1164.775))", b);
    bg::correct(a);
    bg::correct(b);
    bg::union_(a, b, result, exact);
    BOOST_TEST_EQ(result.size(), 1u);
    BOOST_TEST(bg::is_valid(result, exact));
    BOOST_TEST(bg::covered_by(point{571, 1138}, result, exact));
    BOOST_TEST(bg::covered_by(point{544, 1166}, result, exact));

    // #1527: the common exterior survived, but the hole did not.
    bg::read_wkt("POLYGON((-50 -700,200 -700,200 -400,-50 -400,-50 -700),"
                 "(143.71912112544459 -640.85688015695428,-20.531113662680728 -596.48251770665092,"
                 "11.976227963160776 -494.07687345015876,182.20939906121706 -484.68635936161877,"
                 "143.71912112544459 -640.85688015695428))", a);
    bg::read_wkt("POLYGON((-50 -700,200 -700,200 -400,-50 -400,-50 -700),"
                 "(10.550792978348975 -498.56732331977702,16.680339907484505 -493.8173821347923,"
                 "172.99896398156139 -485.19443143605173,180.00197087553684 -493.64278233032871,"
                 "145.38914668438136 -634.08091554282805,136.98192827994293 -639.03673884872705,"
                 "-13.648827749818118 -598.34185781644089,-18.374163168490689 -589.68762480124951,"
                 "10.550792978348975 -498.56732331977702))", b);
    bg::correct(a);
    bg::correct(b);
    result.clear();
    bg::intersection(a, b, result, exact);
    BOOST_TEST_EQ(result.size(), 1u);
    BOOST_TEST_EQ(bg::num_interior_rings(result), 1u);
    BOOST_TEST(bg::is_valid(result, exact));
    BOOST_TEST(!bg::covered_by(point{80, -550}, result, exact));
    BOOST_TEST(bg::covered_by(point{-40, -450}, result, exact));

    // #1531: the last segment must be clipped. The short surviving prefix
    // of that segment can collapse when its endpoint is rounded.
    line input;
    bg::read_wkt("LINESTRING(486.78775379764704 -528.60931833530685,"
                 "499.53787190743543 -538.36997588501538,168.97836602079528 -538.36997588501538)", input);
    bg::read_wkt("POLYGON((143.71912112544459 -640.85688015695428,"
                 "646.73742063138911 -651.05633488141768,256.62589991312916 -352.41243784930231,"
                 "182.20939906121706 -484.68635936161877,143.71912112544459 -640.85688015695428))", a);
    bg::correct(a);
    multi_line clipped;
    bg::difference(input, a, clipped, exact);
    if (BOOST_TEST_EQ(clipped.size(), 1u) && BOOST_TEST_GE(clipped.front().size(), 2u))
    {
        auto const& first = clipped.front().front();
        auto const& last = clipped.front().back();
        BOOST_TEST_EQ(first.x(), input.front().x());
        BOOST_TEST_EQ(first.y(), input.front().y());
        BOOST_TEST(within_ulp_steps(input[1].x(), last.x(), 4));
        BOOST_TEST(within_ulp_steps(input[1].y(), last.y(), 4));
    }
}

int main()
{
    crossing();
    crossing_and_shared_edge();
    shared_edge();
    linear_and_point();
    two_turns_one_rounded_point();
    tangent_component_on_shared_edge();
    innermost_parent();
    subdivided_shared_run();
    earlier_shared_run_event();
    island_between_touching_subtractors();
    wide_integer_input();
    pointer_ring();
    reported_overlay_failures();
    return boost::report_errors();
}
