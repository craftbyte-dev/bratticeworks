#include "bratticeworks/summary.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/results.hpp"
#include "support.hpp"

using Catch::Approx;
using support::edge;
using support::single_loop;

TEST_CASE("a single loop sums up to its fan", "[summary]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(1).length = 2000;
    auto s = bw::solve(n);
    auto sum = bw::summarise(n, s);
    CHECK(sum.airways == 3);
    CHECK(sum.junctions == 4);
    CHECK(sum.fans == 1);
    CHECK(sum.length == 2000);
    CHECK(sum.intake == Approx(200.0).epsilon(1e-6));
    CHECK(sum.fan_air_power == Approx(400.0).epsilon(1e-6));
    CHECK(sum.fan_shaft_power == Approx(600.0).epsilon(1e-6));
    // With no regulator every kilowatt the fan gives is lost to friction.
    CHECK(sum.friction_power == Approx(sum.fan_air_power).epsilon(1e-6));
    CHECK(sum.regulator_power == 0.0);
    CHECK(sum.mine_resistance == Approx(0.05).epsilon(1e-6));
    CHECK(sum.equivalent_orifice == Approx(bw::equivalent_orifice(0.05)).epsilon(1e-6));
}

TEST_CASE("regulators and boosters are counted", "[summary]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    n.branch(3).fixed_quantity = 40.0;
    auto s = bw::solve(n);
    auto sum = bw::summarise(n, s);
    CHECK(sum.regulators == 1);
    CHECK(sum.boosters_needed == 0);
    CHECK(sum.regulator_power == Approx(s.regulator_pressure[3] * 40.0 / 1000.0));
    // The fan's power goes to friction and to the regulator between them.
    CHECK(sum.friction_power + sum.regulator_power == Approx(sum.fan_air_power).epsilon(1e-6));
    n.branch(3).fixed_quantity = 150.0;
    auto over = bw::summarise(n, bw::solve(n));
    CHECK(over.boosters_needed == 1);
    CHECK(over.regulators == 0);
}

TEST_CASE("no single main fan gives no mine resistance", "[summary]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(2).fan.reset();
    auto s = bw::solve(n);
    auto sum = bw::summarise(n, s);
    CHECK_FALSE(sum.mine_resistance.has_value());
    CHECK_FALSE(sum.fan_shaft_power.has_value());
    // Air drawn in against an airway's direction still counts as intake.
    auto m = single_loop(0.01, 0.03, 0.01);
    std::swap(m.branch(0).from, m.branch(0).to);
    CHECK(bw::summarise(m, bw::solve(m)).intake == Approx(200.0).epsilon(1e-6));
}
