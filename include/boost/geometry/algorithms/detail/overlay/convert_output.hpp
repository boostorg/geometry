// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CONVERT_OUTPUT_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_CONVERT_OUTPUT_HPP

#include <boost/geometry/algorithms/convert.hpp>
#include <boost/geometry/strategies/detail.hpp>

#ifndef DOXYGEN_NO_DETAIL
namespace boost { namespace geometry { namespace strategies { namespace detail
{

template <typename Input, typename Output>
inline void umbrella_strategy::convert_output(Input const& input, Output& output)
{
    geometry::convert(input, output);
}

}}}} // namespace boost::geometry::strategies::detail
#endif

#endif
