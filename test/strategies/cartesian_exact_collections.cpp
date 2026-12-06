// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#include <algorithm>
#include <cmath>
#include <cstdint>

#include <boost/core/lightweight_test.hpp>
#include <boost/geometry.hpp>
#include <boost/geometry/geometries/adapted/boost_variant2.hpp>
#include <boost/geometry/strategies/detail/cartesian_exact_default.hpp>
#include <boost/geometry/strategies/relate/cartesian_exact.hpp>
#include <expectation_limits.hpp>

namespace bg = boost::geometry;
using point = bg::model::d2::point_xy<double>;
using line = bg::model::linestring<point>;
using polygon = bg::model::polygon<point>;
using input = bg::model::geometry_collection<boost::variant2::variant<point, line, polygon>>;
using polygons = bg::model::multi_polygon<polygon>;
using points = bg::model::multi_point<point>;
using lines = bg::model::multi_linestring<line>;
using output = bg::model::geometry_collection<boost::variant<points, lines, polygons>>;

namespace sources = bg::strategies::detail::exact_cartesian::source_geometry_detail;

using point3d = bg::model::point<double, 3, bg::cs::cartesian>;
using nonplanar_input = bg::model::geometry_collection<boost::variant2::variant<point, point3d>>;
static_assert(sources::native_sources<double, input, polygon>::value,
              "Explicit exact operations accept collections of supported geometries");
static_assert(!sources::native_sources<double, nonplanar_input, polygon>::value,
              "Every alternative must be planar");
static_assert(!bg::detail::cartesian_exact_default::pair<input, polygon>::value,
              "Explicit collection support does not opt collections into the default");

double area(output const& result)
{
    double total = 0;
    for (auto const& value : result)
        if (auto const* p = boost::get<polygons>(&value))
            total += bg::area(*p);
    return total;
}

int main()
{
    polygon a, b;
    bg::read_wkt("POLYGON((0 0,0 2,3 2,3 0,0 0))", a);
    bg::read_wkt("POLYGON((1 1,4 2,4 -1,1 1))", b);
    points const isolated_point{{-4, 0}};
    lines const isolated_line{line{{-2, 0}, {-2, 1}}};
    input first{a, isolated_point.front()}, second{b, isolated_line.front()};
    bg::strategies::relate::cartesian_exact<double> const exact;

    output result;
    auto const check = [&](double expected_area, bool want_point, bool want_line)
    {
        BOOST_TEST(std::abs(area(result) - expected_area) < 1e-13);
        BOOST_TEST_EQ(result.size(), 1u + unsigned(want_point) + unsigned(want_line));
        bool point_found = false, line_found = false;
        for (auto const& value : result)
        {
            if (auto const* p = boost::get<points>(&value))
                point_found = bg::equals(*p, isolated_point, exact);
            if (auto const* l = boost::get<lines>(&value))
                line_found = bg::equals(*l, isolated_line, exact);
        }
        BOOST_TEST_EQ(point_found, want_point);
        BOOST_TEST_EQ(line_found, want_line);
        result.clear();
    };
    bg::intersection(first, second, result, exact);
    check(23. / 12, false, false);
    bg::union_(first, second, result, exact);
    check(103. / 12, true, true);
    bg::difference(first, second, result, exact);
    check(49. / 12, true, false);
    bg::sym_difference(first, second, result, exact);
    check(20. / 3, true, true);

    auto const next = std::nextafter(1., 2.);
    polygon sliver;
    sliver.outer() = {{1, -2}, {1, 1}, {next, -2}, {1, -2}};
    line const probe{{1, 0}, {2, 0}};
    input const probes{probe}, slivers{sliver};
    BOOST_TEST_EQ(bg::relation(probes, slivers, exact).str(), "101F00212");
    BOOST_TEST(bg::relate(probes, slivers, bg::de9im::mask("101F00212"), exact));

    // Both collections have lines, so relate splits the probe at the polygon
    // boundary and then uses the pieces in further predicates.
    polygon triangle;
    bg::read_wkt("POLYGON((0 0,0 4,4 3,0 0))", triangle);
    input const with_tail{triangle, line{{4, 3}, {5, 0}}};
    input const across{line{{-1, 1}, {6, 1}}};
    BOOST_TEST_EQ(bg::relation(with_tail, across, exact).str(), "1F20F1102");
    BOOST_TEST_EQ(bg::relation(across, with_tail, exact).str(), "101FF0212");

    // The common set consists of an interval in the triangle and a separate
    // crossing with the tail. Neither right-hand endpoint is dyadic.
    result.clear();
    bg::intersection(with_tail, across, result, exact);
    BOOST_TEST_EQ(result.size(), 2u);
    bool segment_found = false, point_found = false;
    for (auto const& value : result)
    {
        if (auto const* member = boost::get<points>(&value))
        {
            if (BOOST_TEST_EQ(member->size(), 1u))
                point_found = within_ulp_steps(14. / 3, member->front().x(), 4)
                    && within_ulp_steps(1., member->front().y(), 4);
        }
        if (auto const* member = boost::get<lines>(&value))
        {
            if (BOOST_TEST_EQ(member->size(), 1u) && BOOST_TEST_EQ(member->front().size(), 2u))
            {
                auto const& a = member->front().front();
                auto const& b = member->front().back();
                segment_found = within_ulp_steps(0., (std::min)(a.x(), b.x()), 4)
                    && within_ulp_steps(4. / 3, (std::max)(a.x(), b.x()), 4)
                    && within_ulp_steps(1., a.y(), 4) && within_ulp_steps(1., b.y(), 4);
            }
        }
    }
    BOOST_TEST(segment_found);
    BOOST_TEST(point_found);

    // The search boxes overlap even though binary64 cannot distinguish any of
    // these original integer coordinates along either axis.
    using int_point = bg::model::d2::point_xy<std::int64_t>;
    using int_line = bg::model::linestring<int_point>;
    using int_collection = bg::model::geometry_collection<boost::variant<int_line>>;
    static_assert(!sources::native_sources<double, int_collection, point>::value,
                  "Collection coordinates must promote without loss");
    std::int64_t const base = std::int64_t(1) << 60;
    int_collection const rising{int_line{{base, base}, {base + 8, base + 1}}};
    int_collection const vertical{int_line{{base + 5, base}, {base + 5, base + 1}}};
    bg::strategies::relate::cartesian_exact<std::int64_t> const int_exact;
    BOOST_TEST_EQ(bg::relation(rising, vertical, int_exact).str(), "0F1FF0102");
    return boost::report_errors();
}
