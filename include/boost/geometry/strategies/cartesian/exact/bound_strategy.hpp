// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_BOUND_STRATEGY_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_BOUND_STRATEGY_HPP

#include <cmath>
#include <iterator>
#include <type_traits>
#include <tuple>
#include <vector>
#include <boost/geometry/algorithms/for_each.hpp>
#include <boost/geometry/algorithms/num_points.hpp>
#include <boost/geometry/geometries/detail/rebind_geometry.hpp>
#include <boost/geometry/strategies/detail/output.hpp>

#include <boost/geometry/strategies/cartesian/exact/coordinate_bounds.hpp>
#include <boost/geometry/strategies/cartesian/exact/implicit_box_clipping.hpp>
#include <boost/geometry/strategies/cartesian/exact/geometry_conversion.hpp>
#include <boost/geometry/strategies/cartesian/exact/implicit_segment_intersection.hpp>
#include <boost/geometry/strategies/cartesian/exact/supported_output.hpp>
#include <boost/geometry/strategies/cartesian/exact/segment.hpp>
#include <boost/geometry/strategies/cartesian/exact/ring_topology_strategy.hpp>
#include <boost/geometry/strategies/cartesian/exact/stable_turn_container.hpp>
#include <boost/geometry/strategies/cartesian/turn_in_ring_winding.hpp>
#include <boost/geometry/strategies/detail/point_location.hpp>
#include <boost/geometry/views/detail/segment_as_subrange.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

template <typename OperationTypes>
class bound_strategy : public relate::cartesian_exact<typename OperationTypes::coordinate_type>
{
    using coordinate = typename OperationTypes::coordinate_type;
    using point = point_ref<OperationTypes>;
    using context_type = geometry_context<OperationTypes>;
    using base = relate::cartesian_exact<coordinate>;
    context_type* m_context = nullptr;
    context_type& context() const { BOOST_ASSERT(m_context); return *m_context; }

    struct topology_type : exact_cartesian::topology<typename OperationTypes::coordinate_type>
    {
        template <std::size_t D, typename A, typename B>
        int compare_coordinate(A const& a, B const& b) const
        { return operation_compare_coordinate<D, OperationTypes>(a, b); }

        template <typename A, typename B>
        auto squared_distance(A const& a, B const& b) const { return make_lazy_squared_distance<OperationTypes>(a, b); }
        template <typename A, typename B, typename P>
        int side_measure_sign(A const& a, B const& b, P const& p) const
        { return operation_orientation<OperationTypes>(a, b, p); }
    };

    struct point_distance
    {
        template <typename A, typename B>
        static auto apply(A const& a, B const& b) { return make_lazy_squared_distance<OperationTypes>(a, b); }
    };

    struct section_type : static_section<typename OperationTypes::coordinate_type>
    {
        template <std::size_t D, typename Point, typename Box>
        static bool preceding(int direction, Point const& point, Box const&, Box const& other)
        {
            using coordinate = geometry::coordinate_type_t<Point>;
            if constexpr (std::is_same<Box, search_box>::value
                && fixed_native_supported<coordinate>::value
                && lossless_coordinate_conversion<coordinate, double>::value)
            {
                // A search limit is already a binary64 enclosure endpoint. The
                // native value converts exactly, including next to an infinite limit.
                return (direction == 1 && static_cast<double>(geometry::get<D>(point)) < geometry::get<0, D>(other))
                    || (direction == -1 && static_cast<double>(geometry::get<D>(point)) > geometry::get<1, D>(other));
            }
            else if constexpr (std::is_same<Box, search_box>::value)
            {
                if (direction == 0) return false;
                double const limit = direction == 1 ? geometry::get<0, D>(other) : geometry::get<1, D>(other);
                // An unbounded search enclosure is valid metadata, but infinity
                // is not a homogeneous point and must never enter exact fallback.
                if (std::isinf(limit)) return direction == 1 ? limit > 0 : direction == -1 && limit < 0;
            }
            return (direction == 1 && bounds_detail::with_bound<0, D, OperationTypes>(other,
                        [&](auto const& bound) { return operation_compare_coordinate<D, OperationTypes>(point, bound); }) < 0)
                || (direction == -1 && bounds_detail::with_bound<1, D, OperationTypes>(other,
                        [&](auto const& bound) { return operation_compare_coordinate<D, OperationTypes>(point, bound); }) > 0);
        }
    };

    struct equal_call
    {
        template <typename A, typename B>
        bool operator()(A const& a, B const& b) const { return operation_equal<OperationTypes>(a, b); }
    };

public:
    template <typename A, typename B>
    bool no_common_boundary_edge(A const& a, B const& b) const
    {
        if constexpr (!(util::is_polygonal<A>::value && util::is_polygonal<B>::value
            && std::is_same<coordinate_type_t<A>, double>::value
            && std::is_same<coordinate_type_t<B>, double>::value)) return false;
        else
        {
            if (geometry::num_points(a, true) > 80 || geometry::num_points(b, true) > 80) return false;
            // Stage C also multiplies the quadratic magnitude by a
            // coefficient >= epsilon^2. The upper budget covers the
            // intermediates of the adaptive sum of the two products.
            constexpr int band = exponent_range::polynomial_band(
                2, 2 * exponent_range::fraction_bits, 8);
            auto safe = [](auto const& p) {
                return exponent_range::contains<band>(get<0>(p))
                    && exponent_range::contains<band>(get<1>(p));
            };
            if (!geometry::all_points_of(a, safe) || !geometry::all_points_of(b, safe)) return false;
            return geometry::all_segments_of(a, [&](auto const& x) {
                return geometry::all_segments_of(b, [&](auto const& y) {
                    auto separated = [](double u, double v, double s, double t) {
                        if (u == v && s == t) return u != s;
                        return (std::max)(u,v) <= (std::min)(s,t) || (std::max)(s,t) <= (std::min)(u,v);
                    };
                    if (separated(get<0>(x.first), get<0>(x.second), get<0>(y.first), get<0>(y.second))
                        || separated(get<1>(x.first), get<1>(x.second), get<1>(y.first), get<1>(y.second)))
                        return true;
                    return native_orientation<double>(x.first, x.second, y.first) != 0
                        || native_orientation<double>(x.first, x.second, y.second) != 0;
                });
            });
        }
    }

    // R-tree's end sentinel default-constructs its stored strategy, but never
    // evaluates it. Actual operations always bind their geometry context explicitly.
    bound_strategy() = default;
    explicit bound_strategy(context_type& context) : m_context(&context) {}
    static constexpr bool uses_overlay_tolerance = false;
    static constexpr bool supports_direct_crossings = true;
    using output_policy = typename OperationTypes::output_policy;
    using segment_position_type = ratio_free_segment_order;
    template <typename P> using intersection_point_type = point;
    template <typename P> using intersection_result_type = segment_intersection_result<OperationTypes>;
    template <typename P> using comparable_distance_type = lazy_squared_distance<OperationTypes>;
    template <typename P> using box_type = search_box;
    struct buffer_turn_enclosure
    {
        search_box enclosure{search_point(0, 0), search_point(0, 0)};
    };

    template <typename Point, typename Box>
    static bool buffer_turn_covered_by(Point const& point, search_box const& enclosure, Box const& box)
    {
        geometry::detail::indexed_point_view<Box const, min_corner> const low(box);
        geometry::detail::indexed_point_view<Box const, max_corner> const high(box);
        auto const& a = enclosure.min_corner();
        auto const& b = enclosure.max_corner();
        if (geometry::get<0>(b) < geometry::get<0>(low)
            || geometry::get<1>(b) < geometry::get<1>(low)
            || geometry::get<0>(a) > geometry::get<0>(high)
            || geometry::get<1>(a) > geometry::get<1>(high)) return false;
        if (geometry::get<0>(a) >= geometry::get<0>(low)
            && geometry::get<1>(a) >= geometry::get<1>(low)
            && geometry::get<0>(b) <= geometry::get<0>(high)
            && geometry::get<1>(b) <= geometry::get<1>(high)) return true;
        return exact_box_predicate<OperationTypes, box_relation::covered_by>::apply(point, box);
    }
    template <typename P> using geometry_box_type = coordinate_bounds<OperationTypes>;
    template <typename G> using ring_measure_type = strategies::detail::topological_ring_tag<point>;
    template <typename G> using overlay_geometry_type = typename geometry::detail::rebind_working<working_geometry_models<OperationTypes>, G>::type;
    template <typename G> using working_type = typename working_output<OperationTypes, G>::type;
    bound_strategy const& output() const { return *this; }

    // A nested operation must retain this operation's context.
    using strategies::detail::umbrella_strategy::with_operands;

    template <typename Default, turn_storage Storage = turn_storage::operation>
    auto make_turn_container() const
    { return stable_turn_container<OperationTypes, typename Default::value_type,
                                   Storage == turn_storage::local>(context()); }

    template <typename Point = void>
    auto segments() const { return implicit_segment_intersection<OperationTypes>(context()); }
    auto location() const { return strategies::detail::point_location<bound_strategy>{*this}; }

    template <typename Point, typename Box>
    auto clipping(Box const& box) const { return implicit_box_clipper<OperationTypes>(context(), box); }
    template <typename A, typename B>
    static bool disjoint_segments(A const& a, B const& b)
    {
        geometry::detail::segment_as_subrange<A> range1(a);
        geometry::detail::segment_as_subrange<B> range2(b);
        auto const result = segment_intersection<coordinate>::apply
            (range1, range2, policies::relate::segments_direction());
        return result.how == 'd';
    }
    template <typename A, typename B, typename Iterator, typename Converter>
    Iterator intersect_segments(A const& a, B const& b, Iterator output, Converter&& convert) const
    {
        return segments().intersect_original_segments(a, b, output, std::forward<Converter>(convert));
    }
    template <typename Strategy>
    static auto topology(Strategy const&) { return topology_type(); }
    template <typename Point>
    auto buffer_winding() const
    { return strategy::buffer::turn_in_ring_winding<exact_number, bound_strategy>(this); }
    static auto segment_position() { return exact_cartesian::segment_position<coordinate>(); }
    static auto ring_topology() { return exact_cartesian::ring_topology<OperationTypes>(); }
    static auto section() { return section_type(); }
    template <typename A, typename B>
    static auto comparable_distance(A const&, B const&) { return point_distance(); }

    template <typename Geometry, typename Box>
    static auto envelope(Geometry const&, Box const&) { return exact_envelope<OperationTypes>{}; }
    template <typename Box, typename Geometry>
    static auto expand(Box const&, Geometry const&) { return expand_coordinate_bounds<OperationTypes>{}; }
    template <typename A, typename B>
    static auto within(A const&, B const&, std::enable_if_t<util::is_box<B>::value>* = nullptr)
    { return exact_box_predicate<OperationTypes, box_relation::within>(); }
    template <typename A, typename B>
    static auto covered_by(A const&, B const&, std::enable_if_t<util::is_box<B>::value>* = nullptr)
    { return exact_box_predicate<OperationTypes, box_relation::covered_by>(); }
    using base::disjoint;
    template <typename A, typename B>
    static auto disjoint(A const&, B const&,
        std::enable_if_t<util::is_box<A>::value && util::is_box<B>::value>* = nullptr)
    { return exact_box_predicate<OperationTypes, box_relation::disjoint>(); }
    template <typename A, typename B>
    static auto disjoint(A const&, B const&,
        std::enable_if_t<util::is_segment<A>::value && util::is_box<B>::value>* = nullptr)
    { return exact_segment_box_disjoint<OperationTypes>(); }

    template <typename Source, typename Destination>
    void convert_geometry(Source const& source, Destination& destination) const
    {
        if constexpr (std::is_same<Source, Destination>::value) destination = source;
        else geometry_converter<OperationTypes>(context()).apply(source, destination);
    }
    template <typename Source, typename Destination>
    void append(Source const& source, Destination& destination) const
    {
        append_converted_output(source, destination,
            [this](auto const& value, auto& converted, auto const& output)
            {
                if constexpr (!util::is_box<std::decay_t<decltype(output)>>::value)
                    working_geometry_detail::validate_supports<OperationTypes>(context(), value);
                convert_geometry(value, converted);
            });
    }

    template <typename Range, typename P>
    static void append_no_duplicates(Range& range, P const& value)
    { append_supported(range, point::borrow(value), exact_cartesian::side<coordinate>(), equal_call(), supported_append_mode::duplicates); }
    template <typename Range, typename P>
    static void append_no_dups_or_spikes(Range& range, P const& value)
    { append_supported(range, point::borrow(value), exact_cartesian::side<coordinate>(), equal_call(), supported_append_mode::spikes); }
    template <typename Range, typename P>
    static void append_no_collinear(Range& range, P const& value)
    { append_supported(range, point::borrow(value), exact_cartesian::side<coordinate>(), equal_call(), supported_append_mode::collinear); }
    template <typename Range>
    static void reverse_range(Range& range)
    { reverse_supported<geometry::closure<Range>::value == closed>(range); }

    template <typename Range>
    static void remove_spikes_at_closure(Range& range)
    {
        while (range.size() >= 4
               && operation_orientation<OperationTypes>(range[range.size() - 2], range.front(), range[1]) == 0)
        {
            auto const closing = range.incoming.back();
            range.erase(range.begin());
            range.pop_back();
            range.pending = closing;
            range.push_back(range.front());
            range.incoming.front() = closing;
        }
    }
    template <typename Range>
    static void fix_closure(Range& range)
    {
        if constexpr (geometry::closure<Range>::value == open)
            if (!range.empty() && operation_equal<OperationTypes>(range.front(), range.back()))
            {
                auto const closing = range.incoming.back();
                range.pop_back();
                if (!range.empty()) range.incoming.front() = closing;
            }
    }

    template <bool Reverse1, bool Reverse2, typename Range, typename A, typename B, typename Identifier>
    void prepare_output_edge(Range& output, A const& a, B const& b, Identifier const& id) const
    {
        auto prepare = [&](auto const& geometry, bool reverse)
        {
            source_geometry_detail::selected_range(geometry, id, [&](auto const& range)
            { output.pending = working_geometry_detail::edge_support(context(), range, id.segment_index, reverse); });
        };
        if (id.source_index == 0) prepare(a, Reverse1); else prepare(b, Reverse2);
    }
    template <bool Reverse, bool RemoveSpikes, typename G, typename Identifier, typename Range>
    void copy_segments(G const& geometry, Identifier const& id, signed_size_type to, Range& output) const
    {
        source_geometry_detail::selected_range(geometry, id, [&](auto const& range)
        {
            using input = std::decay_t<decltype(range)>;
            constexpr bool circular = std::is_same<geometry::tag_t<input>, ring_tag>::value
                                   || std::is_same<geometry::tag_t<input>, box_tag>::value;
            auto const size = source_geometry_detail::range_size(range) + (circular ? 1 : 0);
            auto const& original = working_geometry_detail::conversion_range(range);
            auto const support_at = [&] {
                if constexpr (working_geometry_detail::is_supported_range<std::decay_t<decltype(original)>>::value)
                    return [&](std::size_t index, bool rev)
                    { return working_geometry_detail::edge_support(context(), original, index, rev); };
                else
                    return [&, slot = context().register_range(original)](std::size_t index, bool rev)
                    { return original_edge{slot, source_geometry_detail::source_edge_index(original, index, rev)}; };
            }();
            output.pending = support_at(id.segment_index, Reverse);
            copy_supported<Reverse, RemoveSpikes>(size, circular, id, to, output, exact_cartesian::side<coordinate>(), equal_call(),
                [&](std::size_t index, bool reverse)
                {
                    return context_type::native_vertex(original, source_geometry_detail::source_vertex_index(original, index, reverse));
                },
                support_at);
        });
    }
};

}}}}}

#endif
