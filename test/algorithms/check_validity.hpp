// Boost.Geometry

// Copyright (c) 2017 Barend Gehrels, Amsterdam, the Netherlands.

// This file was modified by Oracle on 2021.
// Modifications copyright (c) 2021, Oracle and/or its affiliates.
// Contributed and/or modified by Adam Wulkiewicz, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_TEST_CHECK_VALIDITY_HPP
#define BOOST_GEOMETRY_TEST_CHECK_VALIDITY_HPP

#include <iostream>
#include <string>
#include <type_traits>
#include <boost/multiprecision/cpp_int.hpp>
#include <boost/geometry/algorithms/convert.hpp>
#include <boost/geometry/algorithms/is_valid.hpp>
#include <boost/geometry/geometries/multi_polygon.hpp>
#include <boost/geometry/geometries/point_xy.hpp>
#include <boost/geometry/geometries/polygon.hpp>
#include <boost/geometry/strategies/relate/cartesian.hpp>

namespace bg = boost::geometry;

template <typename Geometry>
using has_binary_polygon_coordinates = std::integral_constant<bool,
    std::is_same<bg::tag_t<Geometry>, bg::multi_polygon_tag>::value
    && bg::dimension<Geometry>::value == 2
    && std::is_same<bg::cs_tag_t<Geometry>, bg::cartesian_tag>::value
    && (std::is_same<bg::coordinate_type_t<Geometry>, float>::value
        || std::is_same<bg::coordinate_type_t<Geometry>, double>::value)>;

template <typename MultiPolygon>
bool check_binary_polygon_validity(MultiPolygon const& output, std::string& reason, std::true_type)
{
    using rational = boost::multiprecision::cpp_rational;
    using point = bg::model::d2::point_xy<rational>;
    using polygon = bg::model::polygon<point, bg::point_order<MultiPolygon>::value == bg::clockwise,
        bg::closure<MultiPolygon>::value == bg::closed>;
    bg::model::multi_polygon<polygon> exact;
    // Convert the emitted binary values, not their decimal WKT spellings.
    bg::convert(output, exact);
    return bg::is_valid(exact, reason, bg::strategies::relate::cartesian<rational>{});
}

template <typename Geometry>
bool check_binary_polygon_validity(Geometry const& output, std::string& reason, std::false_type)
{
    return bg::is_valid(output, reason);
}

template<typename Geometry>
inline bool is_input_valid(std::string const& case_id, std::string const& subcase,
                         Geometry const& geometry)
{
    std::string message;
    bool const result = bg::is_valid(geometry, message);
    if (! result)
    {
        std::cout << "WARNING: " << case_id << " Input [" << subcase
                  << "] is not considered as valid ("
                  << message << ") this can cause that output is invalid: "
                  << case_id << std::endl;
    }
    return result;
}


template<typename Geometry, typename G1, typename G2>
inline bool is_output_valid(Geometry const& geometry,
                            std::string const& case_id,
                            G1 const& g1, G2 const& g2,
                            bool ignore_validity_on_invalid_input,
                            std::string& message)
{
    bool result = check_binary_polygon_validity(geometry, message, has_binary_polygon_coordinates<Geometry>{});
    if (! result && ignore_validity_on_invalid_input)
    {
        if (! is_input_valid(case_id, "a", g1)
            || ! is_input_valid(case_id, "b", g2))
        {
            // Because input is invalid, output validity is ignored
            result = true;
        }
    }
    return result;
}

template
<
    typename Geometry,
    typename Tag = typename bg::tag<Geometry>::type
>
struct check_validity
{
    template <typename G1, typename G2>
    static inline
    bool apply(Geometry const& geometry,
               std::string const& case_id,
               G1 const& g1, G2 const& g2,
               std::string& message,
               bool ignore_validity_on_invalid_input = true)
    {
        return is_output_valid(geometry, case_id, g1, g2,
                               ignore_validity_on_invalid_input, message);
    }
};

// Specialization for vector of <geometry> (e.g. rings)
template <typename Geometry>
struct check_validity<Geometry, void>
{
    template <typename G1, typename G2>
    static inline
    bool apply(Geometry const& geometry,
               std::string const& case_id,
               G1 const& g1, G2 const& g2,
               std::string& message,
               bool ignore_validity_on_invalid_input = true)
    {
        typedef typename boost::range_value<Geometry>::type single_type;
        for (single_type const& element : geometry)
        {
            if (! is_output_valid(element, case_id, g1, g2,
                                  ignore_validity_on_invalid_input, message))
            {
                return false;
            }
        }
        return true;
    }
};


#endif // BOOST_GEOMETRY_TEST_CHECK_VALIDITY_HPP
