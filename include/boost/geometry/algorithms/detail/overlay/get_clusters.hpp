// Boost.Geometry (aka GGL, Generic Geometry Library)

// Copyright (c) 2021 Barend Gehrels, Amsterdam, the Netherlands.

// This file was modified by Oracle on 2024.
// Modifications copyright (c) 2024 Oracle and/or its affiliates.
// Contributed and/or modified by Vissarion Fysikopoulos, on behalf of Oracle

// Use, modification and distribution is subject to the Boost Software License,
// Version 1.0. (See accompanying file LICENSE_1_0.txt or copy at
// http://www.boost.org/LICENSE_1_0.txt)

#ifndef BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GET_CLUSTERS_HPP
#define BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GET_CLUSTERS_HPP

#include <algorithm>
#include <map>
#include <type_traits>
#include <utility>
#include <vector>

#include <boost/type_traits/is_detected_exact.hpp>

#include <boost/geometry/algorithms/detail/overlay/cluster_info.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_ring.hpp>
#include <boost/range/value_type.hpp>

namespace boost { namespace geometry
{

#ifndef DOXYGEN_NO_DETAIL
namespace detail { namespace overlay
{

template <typename Point>
struct turn_with_point
{
    std::size_t turn_index;
    Point pnt;
};

template <typename Cluster, typename Point>
struct cluster_with_point
{
    Cluster cluster;
    Point pnt;
};

// Use a sweep algorithm to detect clusters
template
<
    typename Turns,
    typename Clusters,
    typename Policy
>
inline void get_clusters(Turns const& turns, Clusters& clusters, Policy const& policy, std::false_type)
{
    using turn_type = typename boost::range_value<Turns>::type;
    using cluster_type = typename Clusters::mapped_type;
    using point_type = typename turn_type::point_type;

    std::vector<turn_with_point<point_type>> points;
    std::size_t turn_index = 0;
    for (auto const& turn : turns)
    {
        if (! turn.discarded)
        {
            points.push_back({turn_index, turn.point});
        }
        turn_index++;
    }

    // Sort the points from top to bottom
    std::sort(points.begin(), points.end(), [&](auto const& e1, auto const& e2)
    {
       return policy.above(e1.pnt, e2.pnt);
    });

    // The output vector will be sorted from bottom too
    std::vector<cluster_with_point<cluster_type, point_type>> clustered_points;

    // Compare points with each other. Performance is O(n log(n)) because of the sorting.
    for (auto it1 = points.begin(); it1 != points.end(); ++it1)
    {
        // Inner loop, iterates until it exceeds coordinates in y-direction
        for (auto it2 = it1 + 1; it2 != points.end(); ++it2)
        {
            if (policy.past_window(it1->pnt, it2->pnt))
            {
                // Points at this y-coordinate or below cannot be equal
                break;
            }
            if (policy.equals(it1->pnt, it2->pnt))
            {
                std::size_t cindex = 0;

                // Most recent clusters (with this y-value) are at the bottom
                // therefore we can stop as soon as the y-value is out of reach (TODO)
                bool found = false;
                for (auto cit = clustered_points.begin();
                     cit != clustered_points.end(); ++cit)
                {
                    found = policy.equals(cit->pnt, it1->pnt);
                    if (found)
                    {
                        break;
                    }
                    cindex++;
                }

                // Add new cluster
                if (! found)
                {
                   cindex = clustered_points.size();
                   cluster_type newcluster;
                   clustered_points.push_back({newcluster, it1->pnt});
                }
                clustered_points[cindex].cluster.turn_indices.insert(it1->turn_index);
                clustered_points[cindex].cluster.turn_indices.insert(it2->turn_index);
            }
        }
    }

    // Convert to map
    signed_size_type cluster_id = 1;
    for (auto& trace : clustered_points)
    {
        clusters[cluster_id++] = trace.cluster;
    }
}

template <typename Turns, typename Clusters, typename Policy>
void get_clusters(Turns const& turns, Clusters& clusters, Policy const& policy, std::true_type)
{
    std::vector<std::size_t> indices;
    std::size_t i = 0;
    for (auto const& turn : turns)
    {
        if (!turn.discarded)
        {
            indices.push_back(i);
        }
        ++i;
    }
    auto const compare = [&](std::size_t a, std::size_t b)
    {
        return policy.compare(turns[a].point, turns[b].point);
    };
    std::sort(indices.begin(), indices.end(), [&](std::size_t a, std::size_t b)
    {
        return compare(a, b) < 0;
    });

    signed_size_type cluster_id = 1;
    for (auto first = indices.begin(); first != indices.end(); )
    {
        auto last = first + 1;
        while (last != indices.end() && compare(*first, *last) == 0)
        {
            ++last;
        }
        if (last - first > 1)
        {
            clusters[cluster_id++].turn_indices.insert(first, last);
        }
        first = last;
    }
}

// An ordered policy must provide a strict weak ordering, with zero
// identifying an equivalence class. The sweep policy need not do so.
template <typename Policy, typename Point>
using cluster_comparison = decltype(std::declval<Policy const&>().compare(
    std::declval<Point const&>(), std::declval<Point const&>()));

template <typename Turns, typename Clusters, typename Policy>
void get_clusters(Turns const& turns, Clusters& clusters, Policy const& policy)
{
    using point = typename boost::range_value<Turns>::type::point_type;
    using ordered = boost::is_detected_exact<int, cluster_comparison, Policy, point>;
    get_clusters(turns, clusters, policy, std::integral_constant<bool, ordered::value>{});
}

}} // namespace detail::overlay
#endif //DOXYGEN_NO_DETAIL


}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GET_CLUSTERS_HPP
