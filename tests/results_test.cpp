#include "bratticeworks/results.hpp"

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "support.hpp"

using Catch::Approx;
using support::edge;
using support::single_loop;

TEST_CASE("junction pressures fall along the air and rise across the fan", "[results]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto s = bw::solve(n);
    auto p = bw::junction_pressures(n, s);
    REQUIRE(p.size() == 4);
    CHECK(p[0] == 0.0);
    CHECK(p[1] == 0.0);
    // 200 m^3/s: the downcast takes 400 Pa and the workings 1200 more.
    CHECK(p[2] == Approx(-400.0).epsilon(1e-6));
    CHECK(p[3] == Approx(-1600.0).epsilon(1e-6));
}

TEST_CASE("a regulator's drop shows between its junctions", "[results]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(1).fixed_quantity = 100.0;
    auto s = bw::solve(n);
    auto p = bw::junction_pressures(n, s);
    // At 100 m^3/s the fan gives 3000 Pa; the upcast takes 100, so the return stands at -2900.
    CHECK(p[3] == Approx(-2900.0).epsilon(1e-6));
    CHECK(p[2] == Approx(-100.0).epsilon(1e-6));
}

TEST_CASE("pressures are the same whichever way round the mesh they are reached", "[results]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    auto s = bw::solve(n);
    auto p = bw::junction_pressures(n, s);
    CHECK(p[2] - p[3] == Approx(s.pressure_drop[1]).epsilon(1e-6));
    CHECK(p[2] - p[3] == Approx(s.pressure_drop[3]).epsilon(1e-6));
}

TEST_CASE("a network without a surface is referred to its first junction", "[results]") {
    bw::Network n;
    auto fan = n.add_fan(support::main_fan());
    auto a = n.add_junction({"A", 0, false});
    auto b = n.add_junction({"B", 0, false});
    auto fb = edge("fan", a, b, 0.0);
    fb.fan = fan;
    n.add_branch(fb);
    n.add_branch(edge("back", b, a, 0.05));
    auto s = bw::solve(n);
    auto p = bw::junction_pressures(n, s);
    CHECK(p[0] == 0.0);
    CHECK(p[1] == Approx(2000.0).epsilon(1e-6));
}

TEST_CASE("fan duties report the operating point", "[results]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto s = bw::solve(n);
    auto duties = bw::fan_duties(n, s);
    REQUIRE(duties.size() == 1);
    const auto& d = duties[0];
    CHECK(d.branch == 2);
    CHECK(d.quantity == Approx(200.0).epsilon(1e-6));
    CHECK(d.pressure == Approx(2000.0).epsilon(1e-6));
    CHECK(d.air_power == Approx(400.0).epsilon(1e-6));
    CHECK(d.shaft_power == Approx(600.0).epsilon(1e-6));
    CHECK(d.efficiency == Approx(2.0 / 3.0).epsilon(1e-6));
    CHECK(d.system_resistance == Approx(0.05).epsilon(1e-6));
    CHECK_FALSE(d.stalled);
    CHECK_FALSE(d.off_curve);
}

TEST_CASE("a throttled fan is flagged as stalled", "[results]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(1).fixed_quantity = 30.0;
    auto s = bw::solve(n);
    auto d = bw::fan_duties(n, s).at(0);
    CHECK(d.stalled);
    CHECK(d.off_curve);
}

TEST_CASE("equivalent orifice, air power and velocity", "[results]") {
    // A mine of 0.05 N s^2/m^8 passes air like a hole of about 5.3 m^2.
    CHECK(bw::equivalent_orifice(0.05) == Approx(std::sqrt(12.0) / 0.65));
    CHECK(bw::equivalent_orifice(0.2) == Approx(bw::equivalent_orifice(0.05) / 2));
    CHECK(bw::air_power(2000.0, 200.0) == Approx(400.0));
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(1).area = 20.0;
    auto s = bw::solve(n);
    CHECK(bw::velocity(n, s, 1) == Approx(10.0).epsilon(1e-6));
    CHECK_FALSE(bw::velocity(n, s, 0).has_value());
}
