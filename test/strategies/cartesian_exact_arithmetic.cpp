// Boost.Geometry
// Distributed under the Boost Software License, Version 1.0.

#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <map>
#include <random>
#include <vector>

#include <boost/core/lightweight_test.hpp>
#include <boost/geometry/algorithms/detail/overlay/get_clusters.hpp>
#include <boost/geometry/geometries/point_xy.hpp>
#include <boost/geometry/strategies/cartesian/exact/coordinate_comparison.hpp>
#include <boost/geometry/strategies/cartesian/exact/forward_error.hpp>
#include <boost/geometry/strategies/cartesian/exact/implicit_segment_intersection.hpp>
#include <boost/geometry/strategies/cartesian/exact/midpoint_query.hpp>
#include <boost/geometry/strategies/cartesian/exact/orientation.hpp>
#include <boost/geometry/strategies/cartesian/exact/predicate_dispatch.hpp>
#include <boost/geometry/strategies/cartesian/exact/segment.hpp>
#include <boost/geometry/strategies/relate/cartesian_exact.hpp>
#include <boost/multiprecision/cpp_int.hpp>
#include <boost/geometry/util/detail/semi_static_error.hpp>
#include <boost/geometry/views/detail/oriented_edge.hpp>
#include <boost/geometry/views/detail/segment_as_subrange.hpp>
#include <expectation_limits.hpp>

namespace bg = boost::geometry;
namespace exact = bg::strategies::detail::exact_cartesian;

template <typename T>
int orientation(bg::model::d2::point_xy<T> const& a,
                bg::model::d2::point_xy<T> const& b,
                bg::model::d2::point_xy<T> const& c)
{
    return exact::native_orientation<T>(a, b, c);
}

void borrowed_intersection()
{
    using point = bg::model::d2::point_xy<double>;
    using line = bg::model::linestring<point>;
    using segment = bg::model::segment<point>;
    using types = exact::operation_types<double,
                                         line, segment>;
    exact::geometry_context<types> context;
    line const a{{0, 0}, {1, 1}};
    segment const b{{0, 1}, {1, 0}};
    auto const indexed = context.native_vertex(b, 1);
    BOOST_TEST(indexed.is_native());
    BOOST_TEST_EQ(indexed.native_coordinate(1), 0.0);

    auto const crossing = context.construct_intersection(
        {context.register_range(a), 0}, {context.register_range(b), 0});
    BOOST_TEST(!crossing.is_native());
    BOOST_TEST(within_ulp_steps(0.5, crossing.approximation(0).value, 4));
    auto const homogeneous = crossing.expanded();
    BOOST_TEST_EQ((homogeneous.x * 2.0 - homogeneous.w).sign(), 0);
    BOOST_TEST_EQ((homogeneous.y * 2.0 - homogeneous.w).sign(), 0);
    point const center(0.5, 0.5), below(0.5, 0.25);
    BOOST_TEST(exact::operation_equal<types>(crossing, center));
    BOOST_TEST_EQ((exact::operation_compare_coordinate<1, types>(crossing, below)), 1);
    BOOST_TEST_EQ(exact::operation_orientation<types>(a.front(), a.back(), crossing), 0);
    exact::midpoint_query<types>::apply(a.front(), crossing, [](auto const& midpoint)
    {
        BOOST_TEST(exact::operation_equal<types>(midpoint, point(0.25, 0.25)));
    });
}

void segment_contacts()
{
    using point = bg::model::d2::point_xy<double>;
    using segment = bg::model::segment<point>;
    using types = exact::operation_types<double,
                                         segment, segment>;
    using policy = bg::policies::relate::segments_intersection_policy<
        exact::segment_intersection_result<types>>;
    exact::geometry_context<types> context;
    exact::implicit_segment_intersection<types> contacts(context);

    auto const intersect = [&](segment const& a, segment const& b)
    {
        bg::detail::segment_as_subrange<segment> const first(a), second(b);
        return contacts.contacts(bg::detail::make_oriented_edge<false>(first, a, 0),
                                 bg::detail::make_oriented_edge<false>(second, b, 0), policy{});
    };
    segment const a{{0, 0}, {1, 1}}, b{{0, 1}, {1, -1}};
    auto const contact = intersect(a, b);
    BOOST_TEST_EQ(contact.direction.how, 'i');
    auto const& crossing = contact.intersection_points;
    BOOST_TEST_EQ(crossing.count, 1u);
    BOOST_TEST(!crossing.intersections[0].is_native());
    auto const x = crossing.intersections[0].expanded();
    BOOST_TEST_EQ((x.x * 3.0 - x.w).sign(), 0);
    BOOST_TEST_EQ((x.y * 3.0 - x.w).sign(), 0);
    BOOST_TEST_EQ(exact::static_orientation(point(0, 0), point(1, 1), crossing.intersections[0]), 0);
    BOOST_TEST_EQ((exact::static_compare_coordinate<0>(crossing.intersections[0], point(0, 0))), 1);

    // This span starts at the implicit 1/3 point, but its original support
    // is still the segment from (0, 0) to (1, 1).
    using path = exact::working_geometry_models<types>::line;
    path clipped;
    clipped.push_back(crossing.intersections[0]);
    clipped.pending = crossing.intersections[0].record().supports[0];
    clipped.push_back(context.native_vertex(a, 1));
    struct span
    {
        using point_type = types::point_type;
        path const& points;
        point_type const& at(std::size_t i) const { return points[i]; }
    };
    span const retained{clipped};
    segment const probe{{1, 0}, {0, 1}};
    bg::detail::segment_as_subrange<segment> const probe_range(probe);
    auto const second_crossing = contacts.contacts(
        bg::detail::make_oriented_edge<false>(retained, clipped, 0),
        bg::detail::make_oriented_edge<false>(probe_range, probe, 0), policy{}).intersection_points;
    BOOST_TEST_EQ(second_crossing.count, 1u);
    BOOST_TEST(second_crossing.intersections[0].record().supports[0].range == crossing.intersections[0].record().supports[0].range
        && second_crossing.intersections[0].record().supports[0].segment == crossing.intersections[0].record().supports[0].segment);
    BOOST_TEST(exact::static_equal_points(second_crossing.intersections[0], point(0.5, 0.5)));

    segment const c{{1, 1}, {2, 0}};
    auto const touch = intersect(a, c).intersection_points;
    BOOST_TEST_EQ(touch.count, 1u);
    BOOST_TEST(touch.intersections[0].is_native());
    BOOST_TEST(exact::static_equal_points(touch.intersections[0], point(1, 1)));

    segment const d{{4, 0}, {0, 0}}, e{{1, 0}, {3, 0}};
    auto const overlap = intersect(d, e).intersection_points;
    BOOST_TEST_EQ(overlap.count, 2u);
    BOOST_TEST(exact::static_equal_points(overlap.intersections[0], point(3, 0)));
    BOOST_TEST(exact::static_equal_points(overlap.intersections[1], point(1, 0)));
    BOOST_TEST_EQ(intersect(a, e).intersection_points.count, 0u);

    struct turn
    {
        using point_type = types::point_type;
        point_type point;
        bool discarded = false;

        explicit turn(point_type value, bool skip = false) : point(value), discarded(skip) {}
    };
    point const rounded(1.0 / 3, 1.0 / 3);
    auto const rounded_ref = types::point_type::borrow(rounded);
    types::point_type retained_point;
    {
        std::vector<turn> turns;
        turns.push_back(turn(intersect(a, b).intersection_points.intersections[0]));
        turns.push_back(turn(rounded_ref));
        turns.push_back(turn(intersect(b, a).intersection_points.intersections[0]));
        turns.push_back(turn(rounded_ref, true));
        namespace overlay = bg::detail::overlay;
        std::map<bg::signed_size_type, overlay::cluster_info> clusters;
        overlay::get_clusters(turns, clusters, exact::bound_strategy<types>(context).clustering());
        BOOST_TEST_EQ(clusters.size(), 1u);
        BOOST_TEST_EQ(clusters.at(1).turn_indices.size(), 2u);
        BOOST_TEST(clusters.at(1).turn_indices.count(0) && clusters.at(1).turn_indices.count(2));
        retained_point = turns[0].point;
    }
    BOOST_TEST(exact::static_equal_points(retained_point, crossing.intersections[0]));
}

void implicit_orientation()
{
    using point = bg::model::d2::point_xy<double>;
    using segment = bg::model::segment<point>;
    using types = exact::operation_types<double,
                                         segment, segment>;
    exact::geometry_context<types> context;
    auto const crossing = [&](segment const& a, segment const& b)
    {
        return context.construct_intersection({context.register_range(a), 0},
                                              {context.register_range(b), 0});
    };
    double const y = std::nextafter(2.0, 3.0);
    segment const a1{{-1, 0}, {1, 0}}, a2{{0, -1}, {0, 1}};
    segment const b1{{0, 1}, {2, 1}}, b2{{1, 0}, {1, 2}};
    segment const c1{{1, y}, {3, y}}, c2{{2, 1}, {2, 3}};
    auto const a = crossing(a1, a2), b = crossing(b1, b2), c = crossing(c1, c2);
    // The determinant is one ULP at 2; the exact predicate must separate it from zero.
    BOOST_TEST_EQ(exact::operation_orientation<types>(a, b, c), 1);
    BOOST_TEST_EQ(exact::operation_orientation<types>(a, c, b), -1);
    BOOST_TEST_EQ(exact::operation_orientation<types>(a, b, b), 0);

    // Exercise exact homogeneous operands with very different exponents.
    point const far(std::ldexp(1.0, 180), 0);
    BOOST_TEST_EQ(exact::operation_orientation<types>(a, b, far), -1);
    exact::midpoint_query<types>::apply(a, far, [&](auto const& midpoint)
    {
        BOOST_TEST(exact::operation_equal<types>(midpoint, point(bg::get<0>(far) / 2, 0)));
    });
}

template <typename Coordinate>
void check_expanded_predicates()
{
    using point = bg::model::d2::point_xy<Coordinate>;
    using segment = bg::model::segment<point>;
    using rational = boost::multiprecision::cpp_rational;
    using types = exact::operation_types<Coordinate,
                                        segment, segment>;
    std::mt19937 generator(523);
    bool const integral = std::is_integral<Coordinate>::value;
    auto const ordinate = [&]() { return Coordinate(10 + generator() % 150) / (integral ? 1 : 100); };
    Coordinate const offset = integral ? Coordinate(std::uint64_t(1) << 60) : Coordinate(0);
    auto const sign = [](rational const& x) { return x.sign(); };
    for (unsigned i = 0; i != 200; ++i)
    {
        exact::geometry_context<types> context;
        std::array<segment, 3> first, second;
        std::array<typename types::point_type, 3> points;
        std::array<rational, 3> x, y;
        for (std::size_t j = 0; j != points.size(); ++j)
        {
            Coordinate const ax = offset + ordinate(), ay = ordinate();
            Coordinate const bx = ax + 1, by = ay + ordinate();
            Coordinate const cy = ay + ordinate(), dy = ay - ordinate();
            first[j] = {{ax, ay}, {bx, by}};
            second[j] = j % 2 == 0 ? segment{{ax, cy}, {bx, dy}} : segment{{bx, dy}, {ax, cy}};
            points[j] = context.construct_intersection({context.register_range(first[j]), 0},
                                                        {context.register_range(second[j]), 0});
            rational const t = (rational(cy) - ay) / (rational(by) - ay + cy - dy);
            x[j] = ax + t * (rational(bx) - ax);
            y[j] = ay + t * (rational(by) - ay);
            for (std::size_t d = 0; d != 2; ++d)
            {
                rational const& expected = d == 0 ? x[j] : y[j];
                float const actual = points[j].template emit<float>(d);
                BOOST_TEST_EQ(actual, expected.convert_to<float>());
            }
        }
        auto const& a = points[0];
        auto const& b = points[1];
        auto const& c = points[2];
        BOOST_TEST_EQ((exact::operation_compare_coordinate<0, types>(a, b)), sign(x[0] - x[1]));
        BOOST_TEST_EQ((exact::operation_compare_coordinate<1, types>(a, b)), sign(y[0] - y[1]));
        BOOST_TEST_EQ(exact::operation_equal<types>(a, b), x[0] == x[1] && y[0] == y[1]);
        BOOST_TEST_EQ(exact::operation_orientation<types>(a, b, c),
            sign((x[1] - x[0]) * (y[2] - y[0]) - (y[1] - y[0]) * (x[2] - x[0])));

        exact::midpoint_query<types>::apply(a, b, [&](auto const& midpoint)
        {
            BOOST_TEST_EQ((exact::operation_compare_coordinate<0, types>(midpoint, c)),
                sign(x[0] + x[1] - 2 * x[2]));
        });
    }
}

template <typename C>
void check_rounded_construction(std::array<C, 8> const& p)
{
    using rational = boost::multiprecision::cpp_rational;
    rational const ax(p[0]), ay(p[1]), cx(p[4]), cy(p[5]);
    rational const ux = rational(p[2]) - ax, uy = rational(p[3]) - ay;
    rational const vx = rational(p[6]) - cx, vy = rational(p[7]) - cy;
    rational const t = ((cx - ax) * vy - (cy - ay) * vx) / (ux * vy - uy * vx);
    std::array<rational, 2> const ideal{{ax + t * ux, ay + t * uy}};
    auto const approximate = exact::construction_rounding::intersection_approximation(p);
    constexpr auto inf = std::numeric_limits<double>::infinity();
    for (std::size_t i = 0; i < ideal.size(); ++i)
    {
        auto const a = exact::construction_rounding::enclose(approximate[i]);
        BOOST_TEST(abs(ideal[i] - rational(a.value)) <= rational(a.error));
        double const previous = std::nextafter(a.value, -inf), next = std::nextafter(a.value, inf);
        rational const lower = (rational(a.value) + rational(previous)) / 2;
        rational const upper = (rational(a.value) + rational(next)) / 2;
        BOOST_TEST(ideal[i] > lower || (ideal[i] == lower && a.value + (previous - a.value) / 2 == a.value));
        BOOST_TEST(ideal[i] < upper || (ideal[i] == upper && a.value + (next - a.value) / 2 == a.value));
    }
}

void check_quotient_tie()
{
    using scalar = bg::detail::precise_math::expansion<1>;
    double const odd_neighbor = std::nextafter(1.0, 2.0);
    scalar const denominator(odd_neighbor);
    auto const numerator = (scalar(1.0) + scalar((odd_neighbor - 1) / 2)) * denominator;
    double rounded = 0;
    BOOST_TEST(exact::construction_rounding::detail::try_round_quotient(numerator, denominator, rounded));
    BOOST_TEST(rounded == 1.0);
}

int main()
{
    constexpr double epsilon = std::numeric_limits<double>::epsilon();
#ifdef BOOST_GEOMETRY_TEST_FORCE_EXACT_FALLBACK
    static_assert(!bg::detail::semi_static_error::filters_enabled, "Test the forced exact stages");
#endif

    // The rounded products in the determinant coincide, but its sign is positive.
    double const step = std::ldexp(1.0, -28);
    BOOST_TEST_EQ(orientation<double>({0, 0}, {1 + step, 1}, {1 + 2 * step, 1 + step}), 1);

    std::int64_t const m = std::int64_t(1) << 62;
    BOOST_TEST_EQ(orientation<std::int64_t>({0, 0}, {m, m + 1}, {m + 1, m + 2}), -1);

    // The individual products exceed signed 128 bits, but differ by one.
    auto const lo = (std::numeric_limits<std::int64_t>::min)();
    auto const hi = (std::numeric_limits<std::int64_t>::max)();
    BOOST_TEST_EQ(orientation<std::int64_t>({lo, lo}, {hi, hi - 1}, {hi - 1, hi - 2}), -1);
    auto const u = (std::numeric_limits<std::uint64_t>::max)();
    BOOST_TEST_EQ(orientation<std::uint64_t>({0, 0}, {u, u - 1}, {u - 1, u - 2}), -1);

    // The two supports meet at (1/2, 1/2) despite cancellation near 2^62.
    std::array<std::int64_t, 8> const wide{{-m, -m, m, m, -m, m + 1, m, 1 - m}};
    auto const expanded = exact::expand_intersection(wide);
    BOOST_TEST_EQ((expanded.x * 2.0 - expanded.w).sign(), 0);
    BOOST_TEST_EQ((expanded.y * 2.0 - expanded.w).sign(), 0);
    check_rounded_construction(wide);

    implicit_orientation();
    check_expanded_predicates<float>();
    check_expanded_predicates<double>();
    check_expanded_predicates<std::int64_t>();
    borrowed_intersection();
    segment_contacts();
    check_quotient_tie();
    check_rounded_construction<double>({{2.125, 1.5, 6.75, 4.25, 3.5, 7.25, 6.25, -0.5}});
    check_rounded_construction<double>({{0, 0, 1, 1, 0, -epsilon / 2, 1, 1 + epsilon}});
    check_rounded_construction<double>({{-0.4, 2, 0.7, 3, 0, -7, 0.1, 9}});
    return boost::report_errors();
}
