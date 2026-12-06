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
    BOOST_TEST_EQ(bg::relation(a, b, exact).str(), "212101212");
    BOOST_TEST(bg::relate(a, b, bg::de9im::mask("T*T***T**"), exact));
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




int main()
{
    crossing();
    shared_edge();
    innermost_parent();
    earlier_shared_run_event();
    island_between_touching_subtractors();
    return boost::report_errors();
}
