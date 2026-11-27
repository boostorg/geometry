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

template <typename Turns, typename Clusters, typename Policy>
void sort_clusters(Turns const& turns, Clusters& clusters, Policy const& policy)
{
    using cluster_type = typename Clusters::mapped_type;

    std::vector<std::size_t> turn_indices;
    std::size_t turn_index = 0;
    for (auto const& turn : turns)
    {
        if (! turn.discarded)
        {
            turn_indices.push_back(turn_index);
        }
        ++turn_index;
    }
    auto const compare = [&](std::size_t a, std::size_t b)
    {
        return policy.compare(turns[a].point, turns[b].point);
    };
    std::sort(turn_indices.begin(), turn_indices.end(), [&](auto a, auto b)
    {
        return compare(a, b) < 0;
    });

    // The comparison orders clusters, with ties denoting the same cluster.
    signed_size_type cluster_id = 1;
    for (auto first = turn_indices.begin(); first != turn_indices.end(); )
    {
        auto last = first + 1;
        while (last != turn_indices.end() && compare(*first, *last) == 0)
        {
            ++last;
        }
        if (last - first > 1)
        {
            cluster_type cluster;
            cluster.turn_indices.insert(first, last);
            clusters[cluster_id++] = cluster;
        }
        first = last;
    }
}

// Preserve the legacy sweep's first-matching-representative rule. The
// matching predicate does not have to define an equivalence relation.
template <typename Turns, typename Clusters, typename Policy>
void sweep_clusters(Turns const& turns, Clusters& clusters, Policy const& policy)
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
       return policy.compare_y(e1.pnt, e2.pnt) > 0;
    });

    // The output vector will be sorted from bottom too
    std::vector<cluster_with_point<cluster_type, point_type>> clustered_points;

    // The sweep window limits the number of candidate comparisons.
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

// compare() must order clusters consistently, with an equivalence relation
// for ties. No assumption about numerical exactness is needed.
template <typename Policy, typename Point, typename = void>
constexpr bool ordered_clustering = false;

template <typename Policy, typename Point>
constexpr bool ordered_clustering<Policy, Point, std::void_t<decltype(
    std::declval<Policy const&>().compare(std::declval<Point const&>(),
                                         std::declval<Point const&>()))>>
    = std::is_same_v<int, decltype(std::declval<Policy const&>().compare(
                            std::declval<Point const&>(), std::declval<Point const&>()))>;

template <typename Turns, typename Clusters, typename Strategy>
void get_clusters(Turns const& turns, Clusters& clusters, Strategy const& strategy)
{
    using point_type = typename boost::range_value<Turns>::type::point_type;
    auto const& policy = strategy.clustering();
    if constexpr (ordered_clustering<std::decay_t<decltype(policy)>, point_type>)
    {
        sort_clusters(turns, clusters, policy);
    }
    else
    {
        sweep_clusters(turns, clusters, policy);
    }
}

}} // namespace detail::overlay
#endif //DOXYGEN_NO_DETAIL


}} // namespace boost::geometry

#endif // BOOST_GEOMETRY_ALGORITHMS_DETAIL_OVERLAY_GET_CLUSTERS_HPP
