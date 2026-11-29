// Boost.Geometry
// Copyright (c) 2026 Tinko Bartels.
// Distributed under the Boost Software License, Version 1.0.

#ifndef BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_SEGMENT_INTERSECTION_HPP
#define BOOST_GEOMETRY_STRATEGIES_CARTESIAN_EXACT_IMPLICIT_SEGMENT_INTERSECTION_HPP

#include <boost/geometry/views/detail/segment_as_subrange.hpp>
#include <boost/geometry/views/detail/oriented_edge.hpp>
#include <boost/geometry/policies/relate/intersection_policy.hpp>
#include <boost/geometry/strategies/cartesian/exact/geometry_conversion.hpp>
#include <boost/geometry/strategies/cartesian/exact/operation_predicates.hpp>
#include <boost/geometry/strategies/cartesian/exact/filtered_segment.hpp>
#include <boost/geometry/strategies/detail/segment_contacts.hpp>

namespace boost { namespace geometry { namespace strategies { namespace detail
{ namespace exact_cartesian
{

// The existing intersection return object owns only its transient numerical
// seeds. Insertion copies them into stable storage; their supports do not change.
template <typename OperationTypes>
struct segment_intersection_result
{
    using point_type = point_ref<OperationTypes>;
    // An overlap has two existing endpoints; straight segments construct at
    // most one new crossing point.
    std::array<intersection_record<OperationTypes>, 1> definitions;
    std::array<point_type, 2> intersections;
    std::size_t count = 0;

    segment_intersection_result()
        : intersections{{point_type(definitions[0]), point_type(definitions[0])}} {}
    segment_intersection_result(segment_intersection_result const& source)
        : definitions(source.definitions), intersections(source.intersections), count(source.count)
    {
        for (std::size_t i = 0; i < count; ++i)
            if (!source.intersections[i].is_native())
                for (std::size_t j = 0; j < definitions.size(); ++j)
                    if (&source.intersections[i].record() == &source.definitions[j])
                        intersections[i] = point_type(definitions[j]);
    }
    segment_intersection_result(segment_intersection_result&& source)
        : segment_intersection_result(static_cast<segment_intersection_result const&>(source)) {}
    segment_intersection_result& operator=(segment_intersection_result const& source)
    {
        if (this != &source)
        {
            definitions = source.definitions;
            intersections = source.intersections;
            count = source.count;
            for (std::size_t i = 0; i < count; ++i)
                if (!source.intersections[i].is_native())
                    for (std::size_t j = 0; j < definitions.size(); ++j)
                        if (&source.intersections[i].record() == &source.definitions[j])
                            intersections[i] = point_type(definitions[j]);
        }
        return *this;
    }
    segment_intersection_result& operator=(segment_intersection_result&& source)
    { return *this = static_cast<segment_intersection_result const&>(source); }
};

template <typename OperationTypes>
class implicit_segment_intersection
{
    geometry_context<OperationTypes>& m_context;
    using point = point_ref<OperationTypes>;
    using coordinate = typename OperationTypes::coordinate_type;

    template <typename Edge>
    static point vertex(Edge const& edge, std::size_t offset)
    {
        auto const& source = working_geometry_detail::conversion_range(edge.source);
        auto const index = source_geometry_detail::source_vertex_index(source, edge.index + offset,
                                                                      Edge::reversed);
        return context_type::native_vertex(source, index);
    }

    using context_type = geometry_context<OperationTypes>;

    template <typename A, typename B>
    struct construction_info
    {
        context_type& context;
        A const& first;
        B const& second;
        int endpoint;

        template <bool Reverse, typename Segment>
        static void copy_native_support(Segment const& segment, coordinate* output)
        {
            auto copy = [](auto const& point, coordinate* to)
            {
                to[0] = static_cast<coordinate>(geometry::get<0>(point));
                to[1] = static_cast<coordinate>(geometry::get<1>(point));
            };
            // Match the direction of the original support, not the view.
            copy(segment.first, output + (Reverse ? 2 : 0));
            copy(segment.second, output + (Reverse ? 0 : 2));
        }

        template <typename Segment1, typename Segment2>
        void calculate(point& output, Segment1 const& a, Segment2 const& b) const
        {
            switch (endpoint)
            {
            case 0: output = vertex(first, 0); return;
            case 1: output = vertex(first, 1); return;
            case 2: output = vertex(second, 0); return;
            case 3: output = vertex(second, 1); return;
            default:
                auto& seed = output.record();
                seed.context = &context;
                seed.supports = {{
                    working_geometry_detail::edge_support(context, first.source, first.index, A::reversed),
                    working_geometry_detail::edge_support(context, second.source, second.index, B::reversed)}};
                seed.is_seed = true;
                if constexpr (operation_predicate_detail::native_operand<geometry::point_type_t<Segment1>>::value
                           && operation_predicate_detail::native_operand<geometry::point_type_t<Segment2>>::value)
                {
                    std::array<coordinate, 8> coordinates;
                    copy_native_support<A::reversed>(a, coordinates.data());
                    copy_native_support<B::reversed>(b, coordinates.data() + 4);
                    BOOST_ASSERT(coordinates == output.producers());
                    seed.numeric.init(coordinates);
                }
                else
                {
                    seed.numeric.init(output.producers());
                }
            }
        }
    };

public:
    using cs_tag = cartesian_tag;
    using point_type = point;
    explicit implicit_segment_intersection(geometry_context<OperationTypes>& context) : m_context(context) {}

    template <typename Edge, typename P>
    static int side(Edge const& edge, P const& probe)
    { return operation_orientation<OperationTypes>(edge.subrange.at(0), edge.subrange.at(1), probe); }

    template <typename A, typename B>
    static bool equal(A const& a, B const& b) { return operation_equal<OperationTypes>(a, b); }

    template <typename Edge, typename P, typename Q>
    static int compare_along(Edge const& edge, P const& p, Q const& q)
    { return compare_along_segment<void, OperationTypes>(edge.subrange.at(0), edge.subrange.at(1), p, q); }

    template <typename Segment1, typename Segment2, typename OutputIterator, typename Converter>
    OutputIterator intersect_original_segments(Segment1 const& first, Segment2 const& second,
                                               OutputIterator out, Converter&& convert) const
    {
        static_assert(std::is_same<geometry::tag_t<Segment1>, segment_tag>::value
                   && std::is_same<geometry::tag_t<Segment2>, segment_tag>::value,
                      "Primitive intersection requires original native segments");
        static_assert(!std::is_same<geometry::point_type_t<Segment1>, point>::value
                   && !std::is_same<geometry::point_type_t<Segment2>, point>::value,
                      "Constructed spans require their original supports");

        auto& result = m_context.template retain<segment_intersection_result<OperationTypes>>();
        geometry::detail::segment_as_subrange<Segment1> range1(first);
        geometry::detail::segment_as_subrange<Segment2> range2(second);
        result = contacts(geometry::detail::make_oriented_edge<false>(range1, first, 0),
                          geometry::detail::make_oriented_edge<false>(range2, second, 0)).data.intersection_points;
        for (auto& definition : result.definitions)
            definition.is_seed = false;
        for (std::size_t i = 0; i != result.count; ++i)
        {
            *out++ = convert(result.intersections[i]);
        }
        return out;
    }

    template <typename A, typename B>
    auto contacts(A const& first, B const& second) const
    {
        // Test the oriented spans, which may be proper subsets of their
        // supports. Only retained results need stable source handles.
        auto const& p0 = first.subrange.at(0);
        auto const& p1 = first.subrange.at(1);
        auto const& q0 = second.subrange.at(0);
        auto const& q1 = second.subrange.at(1);
#ifndef NDEBUG
        BOOST_ASSERT(operation_equal<OperationTypes>(vertex(first, 0), p0));
        BOOST_ASSERT(operation_equal<OperationTypes>(vertex(first, 1), p1));
        BOOST_ASSERT(operation_equal<OperationTypes>(vertex(second, 0), q0));
        BOOST_ASSERT(operation_equal<OperationTypes>(vertex(second, 1), q1));
#endif
        using policy = policies::relate::segments_intersection_policy<segment_intersection_result<OperationTypes>>;
        using selected = segment_endpoint_policy<policy, coordinate>;
        auto const compute = [&] { return cartesian_segment_events::classify<false, selected>(p0, p1, q0, q1,
            [](auto const& a, auto const& b, auto const& p) { return operation_orientation<OperationTypes>(a, b, p); },
            [](auto const& a, auto const& b) { return operation_equal<OperationTypes>(a, b); },
            [&](auto const&, auto const&)
            {
                auto const a0 = vertex(first, 0);
                auto const a1 = vertex(first, 1);
                auto const b0 = vertex(second, 0);
                auto const b1 = vertex(second, 1);
                return collinear_segment_event<selected, coordinate>(
                    model::referring_segment<point const>(a0, a1), model::referring_segment<point const>(b0, b1));
            },
            [&](int endpoint) { return construction_info<A, B>{m_context, first, second, endpoint}; },
            [&](auto const&, int index) { return vertex(first, index); });
        };
        return segment_contact_result<implicit_segment_intersection, typename policy::return_type, A, B>(
            compute, first, second);
    }
};

}}}}}

#endif
