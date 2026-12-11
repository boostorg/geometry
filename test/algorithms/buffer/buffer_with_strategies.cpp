// Boost.Geometry (aka GGL, Generic Geometry Library)
// Unit Test

// Copyright (c) 2015-2019 Barend Gehrels, Amsterdam, the Netherlands.
// Copyright (c) 2022 Adam Wulkiewicz, Lodz, Poland.

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#include <cmath>
#include <limits>

#include "geometry_test_common.hpp"

#include <boost/geometry/algorithms/buffer.hpp>

#include <boost/geometry/strategies/strategies.hpp>
#include <boost/geometry/strategies/relate/cartesian_exact.hpp>

#include <boost/geometry/geometries/geometries.hpp>

// For test
#include <boost/geometry/algorithms/area.hpp>
#include <boost/geometry/algorithms/correct.hpp>
#include <boost/geometry/algorithms/num_points.hpp>
#include <boost/geometry/io/wkt/write.hpp>
#include <boost/geometry/io/wkt/read.hpp>


// This unit test tests boost::geometry::buffer (overload with strategies)
// More detailed tests are, per geometry type, available in buffer_<TYPE>.cpp
// (testing boost::geometry::buffer_inserter)

// SVG's are not created (they are in detailed tests)

static std::string const polygon_simplex = "POLYGON ((0 0,1 5,6 1,0 0))";
static std::string const polygon_empty = "POLYGON()";
static std::string const multi_polygon_empty = "MULTIPOLYGON()";
static std::string const multi_polygon_simplex
    = "MULTIPOLYGON(((0 1,2 5,5 3,0 1)),((1 1,5 2,5 0,1 1)))";


template
<
    typename Geometry,
    typename GeometryOut,
    typename JoinStrategy,
    typename EndStrategy,
    typename SideStrategy,
    typename PointStrategy,
    typename DistanceStrategy
>
void test_with_strategies(std::string const& caseid,
        std::string const& wkt,
        JoinStrategy const& join_strategy,
        EndStrategy const& end_strategy,
        SideStrategy const& side_strategy,
        PointStrategy const& point_strategy,
        DistanceStrategy const& distance_strategy,
        double expected_area,
        std::size_t expected_numpoints,
        double tolerance = 0.01)
{
    namespace bg = boost::geometry;
    Geometry g;
    bg::read_wkt(wkt, g);
    bg::correct(g);

    GeometryOut result;

    bg::buffer(g, result,
                distance_strategy, side_strategy,
                join_strategy, end_strategy, point_strategy);

    BOOST_CHECK_MESSAGE
        (
            bg::num_points(result) == expected_numpoints,
            "Buffer " << caseid
            << " numpoints expected: " << expected_numpoints
            << " detected: " << bg::num_points(result)
        );

    auto const area = bg::area(result);
    auto const difference = area - expected_area;

    BOOST_CHECK_MESSAGE
        (
            bg::math::abs(difference) < tolerance,
            "Buffer " << caseid
            << std::setprecision(12)
            << " area expected: " << expected_area
            << " detected: " << area
        );
}


template <bool Clockwise, typename Point>
void test_all()
{
    typedef bg::model::polygon<Point, Clockwise> polygon;
    typedef bg::model::multi_polygon<polygon> multi_polygon;

    bg::strategy::buffer::join_round join(160);
    bg::strategy::buffer::end_round end(160);
    bg::strategy::buffer::point_circle circle(160);
    bg::strategy::buffer::side_straight side;

    typedef bg::strategy::buffer::distance_symmetric
    <
        typename bg::coordinate_type<Point>::type
    > distance;

    test_with_strategies<multi_polygon, multi_polygon>(
        "multi_polygon_empty", multi_polygon_empty,
        join, end, side, circle, distance(1.0),
        0.0, 0);


    // PostGIS: 34.2550669294223 216 (40 / qcircle)
    // SQL Server: 34.2550419903829 220 (default options)
    test_with_strategies<multi_polygon, multi_polygon>(
        "multi_polygon_simplex", multi_polygon_simplex,
        join, end, side, circle, distance(1.0),
        34.2551, 219);

    test_with_strategies<polygon, multi_polygon>(
        "polygon_empty", polygon_empty,
        join, end, side, circle, distance(1.0),
        0.0, 0);

    //
    // PostGIS: 35.2256914798762 164 (40 / qcircle)
    // SQL Server: 35.2252355201605 153 (default options)
    test_with_strategies<polygon, multi_polygon>(
        "polygon_simplex", polygon_simplex,
        join, end, side, circle, distance(1.0),
        35.2257, 166);
}

struct observed_umbrella : bg::strategies::buffer::cartesian<>
{
    explicit observed_umbrella(bool& used) : m_used(used) {}

    auto section() const
    {
        m_used = true;
        return bg::strategies::buffer::cartesian<>::section();
    }

private:
    bool& m_used;
};

void test_umbrella_forwarding()
{
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point>;
    polygon input;
    bg::read_wkt(polygon_simplex, input);
    bg::correct(input);

    bool used = false;
    bg::model::multi_polygon<polygon> output;
    bg::buffer(input, output, bg::strategy::buffer::distance_symmetric<double>(1),
               bg::strategy::buffer::side_straight{}, bg::strategy::buffer::join_miter{},
               bg::strategy::buffer::end_round{}, bg::strategy::buffer::point_circle{},
               observed_umbrella(used));
    BOOST_CHECK(used);
    BOOST_CHECK(!output.empty());
}

template <bool Closed>
void test_rounded_output_cleanup()
{
    using polygon = bg::model::polygon<bg::model::d2::point_xy<double>, true, Closed>;
    auto result = bg::from_wkt<polygon>(
        "POLYGON((0 0,0 2,0 3,0 2,0 4,4 4,4 2,4 3,4 0,0 0),"
        "(1 1,1 1,1 1,1 1),(1 1,2 1,2 2,1 1))");
    auto expected = bg::from_wkt<polygon>(
        "POLYGON((0 0,0 2,0 4,4 4,4 2,4 3,4 0,0 0),(1 1,2 1,2 2,1 1))");

    // This near-backtrack has nonzero area and must survive unchanged.
    bg::set<0>(result.outer()[7], std::nextafter(4.0, 0.0));
    bg::set<0>(expected.outer()[5], std::nextafter(4.0, 0.0));
    bg::detail::buffer::remove_rounded_backtracks(result,
        bg::strategies::relate::cartesian_exact<double>::side());

    auto const check_ring = [](auto const& actual, auto const& wanted)
    {
        BOOST_REQUIRE_EQUAL(actual.size(), wanted.size());
        for (std::size_t i = 0; i < actual.size(); ++i)
        {
            BOOST_CHECK_EQUAL(bg::get<0>(actual[i]), bg::get<0>(wanted[i]));
            BOOST_CHECK_EQUAL(bg::get<1>(actual[i]), bg::get<1>(wanted[i]));
        }
    };
    check_ring(result.outer(), expected.outer());
    BOOST_REQUIRE_EQUAL(result.inners().size(), 1u);
    check_ring(result.inners().front(), expected.inners().front());
}

void test_optional_buffer_strategy()
{
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point, false>;
    using multi_polygon = bg::model::multi_polygon<polygon>;
    auto const line = bg::from_wkt<bg::model::linestring<point>>(
        "LINESTRING(0 0,-3 5,15 7,17 4,14 2)");
    namespace sb = bg::strategy::buffer;
    sb::distance_asymmetric<double> const distance(0, 3);
    sb::side_straight const side;
    sb::join_round const join(36);
    sb::end_round const end(36);
    sb::point_circle const circle(36);
    multi_polygon default_result, stock, exact;
    bg::buffer(line, default_result, distance, side, join, end, circle);
    bg::buffer(line, stock, distance, side, join, end, circle,
               bg::strategies::buffer::cartesian<>{});
    bg::buffer(line, exact, distance, side, join, end, circle,
               bg::strategies::relate::cartesian_exact<double>{});
    constexpr int digits = std::numeric_limits<double>::max_digits10;
    BOOST_CHECK_EQUAL(bg::to_wkt(default_result, digits), bg::to_wkt(stock, digits));
    // #1167: the independent union of strips and chord caps has this area.
    BOOST_CHECK_CLOSE(bg::area(exact), 74.945028060008937, 1e-8);
}

int test_main(int, char* [])
{
    BoostGeometryWriteTestConfiguration();
    test_umbrella_forwarding();

    test_all<true, bg::model::point<default_test_type, 2, bg::cs::cartesian> >();
    test_rounded_output_cleanup<true>();
    test_rounded_output_cleanup<false>();
    test_optional_buffer_strategy();

    return 0;
}
