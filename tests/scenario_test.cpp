#include "bratticeworks/scenario.hpp"

#include <cmath>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/error.hpp"
#include "support.hpp"

namespace scenario = bw::scenario;
using Catch::Approx;
using Catch::Matchers::ContainsSubstring;
using Kind = scenario::Change::Kind;
using support::edge;
using support::single_loop;

namespace {

/// Two districts with the second held at 40 m^3/s by a regulator.
bw::Network regulated() {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    n.branch(3).fixed_quantity = 40.0;
    return n;
}

}  // namespace

TEST_CASE("changes are read from text", "[scenario]") {
    auto stop = scenario::parse("stop main");
    CHECK(stop.kind == Kind::stop);
    CHECK(stop.target == "main");
    auto speed = scenario::parse("speed main 0.85");
    CHECK(speed.kind == Kind::speed);
    CHECK(speed.value == 0.85);
    CHECK(scenario::parse("RESISTANCE E5 0.3").kind == Kind::resistance);
    CHECK(scenario::parse("scale E5 2").value == 2.0);
    CHECK(scenario::parse("close E5").value == scenario::default_stopping);
    CHECK(scenario::parse("close E5 800").value == 800.0);
    CHECK(scenario::parse("unfix E5").kind == Kind::unfix);
    CHECK(scenario::parse("reverse main").value == scenario::default_reversal);
    CHECK(scenario::parse("reverse main 0.5").value == 0.5);
    for (const char* bad :
         {"", "stop", "stop a b", "speed main", "speed main fast", "scale E5", "close",
          "close E5 1 2", "blast E5", "unfix", "reverse", "reverse main 0.5 1"}) {
        INFO(bad);
        CHECK_THROWS_AS(scenario::parse(bad), bw::InputError);
    }
}

TEST_CASE("freezing turns fixed quantities into the regulators that held them", "[scenario]") {
    auto n = regulated();
    auto s = bw::solve(n);
    auto frozen = scenario::freeze(n, s);
    CHECK_FALSE(frozen.branch(3).fixed_quantity.has_value());
    CHECK(frozen.branch(3).resistance > 0.12);
    // Solved again with nothing changed, the frozen network carries the same air.
    auto again = bw::solve(frozen);
    for (std::size_t b = 0; b < n.branches().size(); ++b) {
        CHECK(again.quantity[b] == Approx(s.quantity[b]).epsilon(1e-6));
    }
}

TEST_CASE("a fixed quantity that needed a booster is freed", "[scenario]") {
    auto n = regulated();
    n.branch(3).fixed_quantity = 150.0;
    auto frozen = scenario::freeze(n, bw::solve(n));
    CHECK_FALSE(frozen.branch(3).fixed_quantity.has_value());
    CHECK(frozen.branch(3).resistance == 0.12);
}

TEST_CASE("stopping the main fan leaves only natural ventilation", "[scenario]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto stopped = scenario::apply(n, {scenario::parse("stop main")});
    CHECK_FALSE(stopped.branch(2).fan.has_value());
    auto s = bw::solve(stopped);
    CHECK(std::abs(s.quantity[1]) < 1e-6);
    // The original is untouched.
    CHECK(n.branch(2).fan.has_value());
}

TEST_CASE("slowing a fan and changing airways", "[scenario]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto slow = scenario::apply(n, {scenario::parse("speed main 0.9")});
    CHECK(bw::solve(slow).quantity[1] == Approx(180.0).epsilon(1e-6));
    auto stiffer = scenario::apply(n, {scenario::parse("scale workings 2")});
    CHECK(stiffer.branch(1).resistance == Approx(0.06));
    auto set = scenario::apply(n, {scenario::parse("resistance workings 0.5")});
    CHECK(set.branch(1).resistance == 0.5);
    auto closed = scenario::apply(n, {scenario::parse("close workings 100")});
    CHECK(closed.branch(1).resistance == Approx(100.03));
    // Changes are made in order.
    auto both = scenario::apply(
        n, {scenario::parse("resistance workings 0.1"), scenario::parse("scale workings 3")});
    CHECK(both.branch(1).resistance == Approx(0.3));
}

TEST_CASE("knocking out a regulator sends the air down that district", "[scenario]") {
    auto n = regulated();
    auto base = bw::solve(n);
    auto frozen = scenario::freeze(n, base);
    auto open = scenario::apply(frozen, {scenario::parse("resistance second 0.12")});
    auto after = bw::solve(open);
    auto diff = scenario::compare(base, after);
    REQUIRE(diff.size() == 4);
    CHECK(diff[3].before == Approx(40.0));
    CHECK(diff[3].after > 40.0);
    CHECK(diff[1].after < diff[1].before);
    CHECK(diff[3].relative().value() > 0);
    CHECK_FALSE(diff[3].reversed());
    auto unfixed = scenario::apply(n, {scenario::parse("unfix second")});
    CHECK_FALSE(unfixed.branch(3).fixed_quantity.has_value());
}

TEST_CASE("differences note reversals and air from nothing", "[scenario]") {
    scenario::Difference flip{0, 2.0, -1.0};
    CHECK(flip.reversed());
    CHECK(flip.change() == -3.0);
    CHECK(flip.relative() == Approx(-1.5));
    scenario::Difference stilled{0, 155.8, -1e-9};
    CHECK_FALSE(stilled.reversed());
    scenario::Difference fresh{0, 0.0, 4.0};
    CHECK_FALSE(fresh.relative().has_value());
    CHECK_FALSE(fresh.reversed());
    bw::Solution a;
    a.quantity = {1.0};
    bw::Solution b;
    CHECK_THROWS_AS(scenario::compare(a, b), std::logic_error);
}

TEST_CASE("changes to what is not there are refused", "[scenario]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    CHECK_THROWS_WITH(scenario::apply(n, {scenario::parse("stop booster")}),
                      ContainsSubstring("no fan 'booster'"));
    CHECK_THROWS_WITH(scenario::apply(n, {scenario::parse("close E9")}),
                      ContainsSubstring("no airway 'E9'"));
    CHECK_THROWS_AS(scenario::apply(n, {scenario::parse("speed main 0")}), bw::InputError);
    CHECK_THROWS_AS(scenario::apply(n, {scenario::parse("resistance workings -1")}),
                    bw::InputError);
    CHECK_THROWS_AS(scenario::apply(n, {scenario::parse("scale workings -2")}), bw::InputError);
}

TEST_CASE("a reversed fan drives the air back the other way", "[scenario]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto base = bw::solve(n);
    auto reversed = scenario::apply(n, {scenario::parse("reverse main")});
    CHECK(reversed.branch(2).from == n.branch(2).to);
    auto after = bw::solve(reversed);
    auto diff = scenario::compare(n, base, reversed, after);
    // At six tenths of its speed against the same mine, the fan gives six tenths of the air.
    for (const auto& d : diff) {
        CHECK(d.reversed());
        CHECK(d.after == Approx(-0.6 * d.before).epsilon(1e-6));
    }
    // Compared without the networks, the fan's own airway looks unchanged in direction.
    CHECK(scenario::compare(base, after)[2].after > 0);
    CHECK_THROWS_AS(scenario::apply(n, {scenario::parse("reverse main 1.5")}), bw::InputError);
    auto spare = n;
    spare.add_fan(support::main_fan("spare"));
    CHECK_THROWS_WITH(scenario::apply(spare, {scenario::parse("reverse spare")}),
                      ContainsSubstring("not installed"));
}
