# Boost.Geometry
# Copyright (c) 2024 Barend Gehrels, Amsterdam, the Netherlands.
# Use, modification and distribution is subject to the Boost Software License,
# Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
# http://www.boost.org/LICENSE_1_0.txt)

foreach(item IN ITEMS
    andoyer
    buffer_join
    buffer_join_geo
    buffer_side_straight
    cartesian_exact_arithmetic
    cartesian_exact_boxes
    cartesian_exact_collections
    cartesian_exact_topology
    cross_track
    crossings_multiply
    distance_default_result
    distance_cross_track
    douglas_peucker
    envelope_segment
    franklin
    haversine
    point_in_box
    projected_point
    pythagoras
    pythagoras_point_box
    segment_intersection
    segment_intersection_collinear
    segment_intersection_geo
    segment_intersection_sph
    spherical_side
    side_rounded_input
    thomas
    transform_cs
    transformer
    matrix_transformer
    vincenty
    winding
  )
  boost_geometry_add_unit_test("strategies" ${item})
endforeach()

boost_geometry_add_unit_test("strategies_fallback" cartesian_exact_arithmetic)
target_compile_definitions(${BOOST_GEOMETRY_UNIT_TEST_NAME}
  PRIVATE BOOST_GEOMETRY_TEST_FORCE_EXACT_FALLBACK)

# The exact kernel assumes that error-free transforms are not contracted.
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang|GNU")
  target_compile_options(${BOOST_GEOMETRY_UNIT_TEST_NAME} PRIVATE -ffp-contract=off)
  foreach(item IN ITEMS cartesian_exact_arithmetic cartesian_exact_boxes cartesian_exact_collections cartesian_exact_topology)
    target_compile_options(boost_geometry_strategies_${item} PRIVATE -ffp-contract=off)
  endforeach()
endif()

if(CMAKE_CXX_COMPILER_ID STREQUAL "MSVC")
  target_compile_options(boost_geometry_strategies_cartesian_exact_collections PRIVATE /permissive-)
endif()
