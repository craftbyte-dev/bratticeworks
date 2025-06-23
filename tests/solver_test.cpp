#include "bratticeworks/solver.hpp"

#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/error.hpp"
#include "support.hpp"

using bw::Network;
using Catch::Approx;
using support::drop;
using support::edge;
using support::single_loop;

namespace {

/// The single loop with the workings split into two districts and a crosscut joining them.
Network bridge(double crosscut) {
    Network n;
    auto fan = n.add_fan(support::main_fan());
    auto dc = n.add_junction({"DC", 0, true});
    auto uc = n.add_junction({"UC", 0, true});
    auto a = n.add_junction({"A", -400, false});
    auto b = n.add_junction({"B", -400, false});
    auto c = n.add_junction({"C", -400, false});
    auto d = n.add_junction({"D", -400, false});
    n.add_branch(edge("downcast", dc, a, 0.005));
    n.add_branch(edge("north-in", a, b, 0.02));
    n.add_branch(edge("south-in", a, c, 0.06));
    n.add_branch(edge("north-out", b, d, 0.07));
    n.add_branch(edge("south-out", c, d, 0.03));
    n.add_branch(edge("crosscut", b, c, crosscut));
    auto up = edge("upcast", d, uc, 0.005);
    up.fan = fan;
    n.add_branch(up);
    return n;
}

/// The net flow into each junction, which the solution must make zero.
std::vector<double> imbalance(const Network& n, const bw::Solution& s) {
    std::vector<double> net(n.node_count(), 0.0);
    auto map = n.node_map();
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        net[map[n.branch(i).from]] -= s.quantity[i];
        net[map[n.branch(i).to]] += s.quantity[i];
    }
    return net;
}

}  // namespace

TEST_CASE("a single loop runs at the fan's operating point", "[solver]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto s = bw::solve(n);
    // The whole mine is 0.05 N s^2/m^8, which meets the fan at 200 m^3/s and 2000 Pa.
    for (double q : s.quantity) {
        CHECK(q == Approx(200.0).epsilon(1e-6));
    }
    CHECK(s.fan_pressure[2] == Approx(2000.0).epsilon(1e-6));
    CHECK(s.fan_pressure[0] == 0.0);
    CHECK(s.pressure_drop[1] == Approx(1200.0).epsilon(1e-6));
    CHECK(s.meshes.size() == 1);
    CHECK(s.iterations >= 1);
    CHECK(s.last_correction < 1e-6);
}

TEST_CASE("parallel districts share the air by the square root of their resistances", "[solver]") {
    Network n = single_loop(0.01, 0.03, 0.01);
    // A second district beside the first, four times as stiff.
    n.add_branch(edge("second", 2, 3, 0.12));
    auto s = bw::solve(n);
    CHECK(s.quantity[1] / s.quantity[3] == Approx(2.0).epsilon(1e-6));
    // Together they make 0.03 / 2.25 in parallel, so the mine is lighter and the fan does more.
    std::vector<double> pair{0.03, 0.12};
    double total = 0.02 + bw::airway::parallel(pair);
    auto expected = n.fan(0).curve.operating_point(total);
    REQUIRE(expected.has_value());
    CHECK(s.quantity[2] == Approx(*expected).epsilon(1e-6));
    CHECK(s.quantity[1] + s.quantity[3] == Approx(s.quantity[2]).epsilon(1e-9));
}

TEST_CASE("air balances at every junction and pressure around every mesh", "[solver]") {
    auto n = bridge(0.2);
    auto s = bw::solve(n);
    for (double net : imbalance(n, s)) {
        CHECK(std::abs(net) < 1e-9);
    }
    for (const auto& m : s.meshes) {
        double sum = 0;
        for (const auto& mb : m.branches) {
            sum += mb.sign * (s.pressure_drop[mb.branch] - s.fan_pressure[mb.branch]);
        }
        CHECK(std::abs(sum) < 1e-3);
    }
}

TEST_CASE("air in a crosscut flows from the higher pressure side", "[solver]") {
    // North in is light and north out is stiff, so B stands at a higher pressure than C.
    auto s = bw::solve(bridge(0.2));
    CHECK(s.quantity[5] > 0);
    // Swapping the districts reverses the crosscut.
    Network n = bridge(0.2);
    std::swap(n.branch(1).resistance, n.branch(2).resistance);
    std::swap(n.branch(3).resistance, n.branch(4).resistance);
    auto t = bw::solve(n);
    CHECK(t.quantity[5] == Approx(-s.quantity[5]).epsilon(1e-6));
}

TEST_CASE("a balanced bridge carries nothing across", "[solver]") {
    Network n = bridge(0.2);
    n.branch(3).resistance = 0.02 * 0.03 / 0.06;
    auto s = bw::solve(n);
    CHECK(std::abs(s.quantity[5]) < 1e-6);
}

TEST_CASE("a network with no fan carries no air", "[solver]") {
    Network n;
    auto s1 = n.add_junction({"S", 0, true});
    auto a = n.add_junction({"A", -100, false});
    n.add_branch(edge("in", s1, a, 0.1));
    n.add_branch(edge("out", a, s1, 0.2));
    auto s = bw::solve(n);
    CHECK(std::abs(s.quantity[0]) < 1e-6);
    CHECK(std::abs(s.quantity[1]) < 1e-6);
}

TEST_CASE("iterations that do not settle are reported", "[solver]") {
    auto n = bridge(0.2);
    bw::SolveOptions tight;
    tight.max_iterations = 1;
    tight.tolerance = 1e-12;
    CHECK_THROWS_AS(bw::solve(n, tight), bw::NetworkError);
}

TEST_CASE("fans are installed once and never beside a fixed quantity", "[solver]") {
    Network n = single_loop(0.01, 0.03, 0.01);
    CHECK(n.find_fan("main") == 0);
    CHECK_FALSE(n.find_fan("booster").has_value());
    CHECK_THROWS_AS(n.add_fan(support::main_fan()), bw::InputError);
    CHECK_THROWS_AS(n.add_fan(support::main_fan("")), bw::InputError);
    auto twice = edge("again", 2, 3, 0.1);
    twice.fan = 0;
    CHECK_THROWS_AS(n.add_branch(twice), bw::InputError);
    auto missing = edge("missing", 2, 3, 0.1);
    missing.fan = 7;
    CHECK_THROWS_AS(n.add_branch(missing), bw::InputError);
    auto booster = n.add_fan(support::main_fan("booster"));
    auto both = edge("both", 2, 3, 0.1);
    both.fan = booster;
    both.fixed_quantity = 20.0;
    CHECK_THROWS_AS(n.add_branch(both), bw::InputError);
    CHECK(drop(0.1, -2.0) == Approx(-0.4));
}

TEST_CASE("a fixed quantity is held and its regulator sized", "[solver]") {
    Network n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    // Hold the second district at 40 m^3/s; the first takes the rest of what the fan gives.
    n.branch(3).fixed_quantity = 40.0;
    auto s = bw::solve(n);
    CHECK(s.quantity[3] == Approx(40.0));
    CHECK(s.quantity[1] + 40.0 == Approx(s.quantity[2]).epsilon(1e-9));
    // Both districts see the same pressure between pit bottom and return, so the regulator
    // makes up the difference between them.
    double across = drop(0.03, s.quantity[1]);
    double reg = s.regulator_pressure[3];
    CHECK(reg == Approx(across - drop(0.12, 40.0)).epsilon(1e-6));
    CHECK(reg > 0);
    CHECK(s.regulator_pressure[1] == 0.0);
    // Regulator plus airway resistance pass exactly 40 m^3/s at that pressure.
    double rr = bw::regulator_resistance(reg, 40.0);
    CHECK(drop(0.12 + rr, 40.0) == Approx(across).epsilon(1e-6));
}

TEST_CASE("a fixed quantity the split cannot pass needs a booster", "[solver]") {
    Network n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    n.branch(3).fixed_quantity = 150.0;
    auto s = bw::solve(n);
    CHECK(s.quantity[3] == Approx(150.0));
    // The first district now carries less than the second, yet the second is far stiffer.
    CHECK(s.regulator_pressure[3] < 0);
    CHECK(bw::regulator_resistance(s.regulator_pressure[3], 150.0) == 0.0);
    CHECK(bw::regulator_resistance(10.0, 0.0) == 0.0);
}

TEST_CASE("fixing the quantity of a single loop throttles the main fan", "[solver]") {
    Network n = single_loop(0.01, 0.03, 0.01);
    n.branch(1).fixed_quantity = 100.0;
    auto s = bw::solve(n);
    for (double q : s.quantity) {
        CHECK(q == Approx(100.0));
    }
    // The fan gives 3000 Pa at 100 m^3/s and the mine takes 500 of it.
    CHECK(s.regulator_pressure[1] == Approx(2500.0).epsilon(1e-9));
    CHECK(s.fan_pressure[2] == Approx(3000.0).epsilon(1e-9));
}

TEST_CASE("Newton's method finds the same air in fewer passes", "[solver]") {
    bw::SolveOptions newton;
    newton.method = bw::Method::newton;
    for (double crosscut : {0.05, 0.2, 1.0}) {
        INFO(crosscut);
        auto n = bridge(crosscut);
        auto hc = bw::solve(n);
        auto nr = bw::solve(n, newton);
        for (std::size_t b = 0; b < n.branches().size(); ++b) {
            CHECK(nr.quantity[b] == Approx(hc.quantity[b]).epsilon(1e-7));
        }
        CHECK(nr.iterations <= hc.iterations);
    }
}

TEST_CASE("Newton's method holds fixed quantities too", "[solver]") {
    Network n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    n.branch(3).fixed_quantity = 40.0;
    bw::SolveOptions newton;
    newton.method = bw::Method::newton;
    auto hc = bw::solve(n);
    auto nr = bw::solve(n, newton);
    CHECK(nr.quantity[3] == Approx(40.0));
    CHECK(nr.regulator_pressure[3] == Approx(hc.regulator_pressure[3]).epsilon(1e-6));
    // Every mesh fixed leaves Newton nothing to do.
    Network all = single_loop(0.01, 0.03, 0.01);
    all.branch(1).fixed_quantity = 100.0;
    CHECK(bw::solve(all, newton).quantity[1] == Approx(100.0));
}
