// Boost.Geometry

// Unit Test

// Copyright (c) 2023 Barend Gehrels, Amsterdam, the Netherlands.

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

// This unit test is verifying some issues which do not use WKT,
// or are not expressable as WKT (for example by the use of an epsilon)

#include <geometry_test_common.hpp>

#include <boost/geometry/algorithms/area.hpp>
#include <boost/geometry/algorithms/union.hpp>
#include <boost/geometry/geometries/geometries.hpp>
#include <boost/geometry/strategies/relate/cartesian.hpp>
#include <boost/geometry/strategies/relate/cartesian_exact.hpp>

#include <limits>

template <typename T, typename Strategy>
void issue_1103(Strategy const& strategy, std::size_t components)
{
    using point_t = bg::model::d2::point_xy<T>;
    using polygon_t = bg::model::polygon<point_t, true, true>;

    polygon_t poly1;
    bg::append(poly1, point_t(1, 1));
    bg::append(poly1, point_t(1, std::numeric_limits<T>::epsilon()));
    bg::append(poly1, point_t(0, std::numeric_limits<T>::epsilon()));
    bg::append(poly1, point_t(0, 1));
    bg::append(poly1, point_t(1, 1));

    polygon_t poly2;
    bg::append(poly2, point_t(1, 0));
    bg::append(poly2, point_t(1, -1));
    bg::append(poly2, point_t(0, -1));
    bg::append(poly2, point_t(0, 0));
    bg::append(poly2, point_t(1, 0));

    bg::model::multi_polygon<polygon_t> result;
    bg::union_(poly1, poly2, result, strategy);

    // Before commit b1bebca the tolerance-based result was empty.
    BOOST_CHECK_EQUAL(boost::size(result), components);
    BOOST_CHECK_CLOSE(2.0, bg::area(result), 0.0001);
}

int test_main(int, char* [])
{
    bg::strategies::relate::cartesian<> const legacy;
    issue_1103<double>(legacy, 1);
    issue_1103<long double>(legacy, 1);
    // The gap is nonzero in binary64, so exact topology keeps both polygons.
    issue_1103<double>(bg::strategies::relate::cartesian_exact<double>{}, 2);

    return 0;
}
