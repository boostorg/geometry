# Boost.Geometry
# Copyright (c) 2024 Barend Gehrels, Amsterdam, the Netherlands.
# Use, modification and distribution is subject to the Boost Software License,
# Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
# http://www.boost.org/LICENSE_1_0.txt)

add_subdirectory(union)
add_subdirectory(intersection)
add_subdirectory(difference)
add_subdirectory(sym_difference)

foreach(item IN ITEMS
    set_ops_areal_areal
    parallel_graph_arcs
    clustered_difference
        )
  boost_geometry_add_unit_test("algorithms" ${item})
endforeach()

if (APPLE AND BOOST_GEOMETRY_HONOR_FP_PRAGMAS)
  # These fixtures depend on separate rounding during subdivision and
  # near-zero area measurement, outside the exact predicate kernel.
  target_compile_options(boost_geometry_algorithms_clustered_difference PRIVATE -ffp-contract=off)
  target_compile_options(boost_geometry_algorithms_difference PRIVATE -ffp-contract=off)
endif()
