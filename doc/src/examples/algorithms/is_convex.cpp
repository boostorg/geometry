// Boost.Geometry (aka GGL, Generic Geometry Library)

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

//[is_convex
//` Two convex polygons need not form a convex multi-polygon.

#include <iostream>
#include <boost/geometry.hpp>
#include <boost/geometry/geometries/point_xy.hpp>

int main()
{
    namespace bg = boost::geometry;
    using point = bg::model::d2::point_xy<double>;
    using polygon = bg::model::polygon<point>;

    bg::model::multi_polygon<polygon> mp;
    bg::read_wkt("MULTIPOLYGON(((0 0,0 1,1 0,0 0)),((2 0,2 1,3 0,2 0)))", mp);

    std::cout << std::boolalpha
              << "First polygon: " << bg::is_convex(mp[0]) << '\n'
              << "Second polygon: " << bg::is_convex(mp[1]) << '\n'
              << "Multi-polygon: " << bg::is_convex(mp) << '\n';
    return 0;
}
//]

//[is_convex_output
/*`
Output:
[pre
First polygon: true
Second polygon: true
Multi-polygon: false
]
*/
//]
