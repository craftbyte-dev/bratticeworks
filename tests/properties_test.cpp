// Properties that must hold for any network, checked over many random ones. The generator is
// seeded, so a failure names the same network every time it is run.

#include <algorithm>
#include <cmath>
#include <random>
#include <string>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/duct.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/solver.hpp"
#include "support.hpp"

using Catch::Approx;

namespace {

/// A random mine: a surface, a downcast and an upcast with the main fan, and between their feet
/// a tangle of junctions joined by a spanning chain and then extra airways at random.
bw::Network random_mine(std::mt19937& rng, int junctions, int extra) {
    std::uniform_real_distribution<double> resistance(0.005, 0.5);
    std::uniform_real_distribution<double> depth(-600.0, -300.0);
    bw::Network n;
    auto fan = n.add_fan(support::main_fan());
    auto dc = n.add_junction({"DC", 0, true});
    auto uc = n.add_junction({"UC", 10, true});
    std::vector<std::size_t> under;
    for (int i = 0; i < junctions; ++i) {
        under.push_back(n.add_junction({"J" + std::to_string(i), depth(rng), false}));
    }
    int id = 0;
    auto add = [&](std::size_t from, std::size_t to, double r) {
        n.add_branch(support::edge("A" + std::to_string(id++), from, to, r));
    };
    add(dc, under.front(), 0.005);
    for (std::size_t i = 1; i < under.size(); ++i) {
        std::uniform_int_distribution<std::size_t> earlier(0, i - 1);
        add(under[earlier(rng)], under[i], resistance(rng));
    }
    std::uniform_int_distribution<std::size_t> any(0, under.size() - 1);
    for (int e = 0; e < extra; ++e) {
        auto a = under[any(rng)];
        auto b = under[any(rng)];
        if (a != b) {
            add(a, b, resistance(rng));
        }
    }
    auto up = support::edge("UPCAST", under.back(), uc, 0.004);
    up.fan = fan;
    n.add_branch(up);
    return n;
}

}  // namespace

TEST_CASE("solved networks keep Kirchhoff's laws", "[properties]") {
    std::mt19937 rng(20250530);
    for (int trial = 0; trial < 200; ++trial) {
        INFO("trial " << trial);
        auto n = random_mine(rng, 4 + trial % 12, trial % 9);
        auto s = bw::solve(n);
        // Air neither gathers nor vanishes at a junction.
        std::vector<double> net(n.node_count(), 0.0);
        auto map = n.node_map();
        double biggest = 0;
        for (std::size_t b = 0; b < n.branches().size(); ++b) {
            net[map[n.branch(b).from]] -= s.quantity[b];
            net[map[n.branch(b).to]] += s.quantity[b];
            biggest = std::max(biggest, std::abs(s.quantity[b]));
        }
        for (double x : net) {
            CHECK(std::abs(x) < 1e-9 * std::max(1.0, biggest));
        }
        // Pressure balances around every mesh.
        for (const auto& m : s.meshes) {
            double sum = 0;
            for (const auto& mb : m.branches) {
                sum += mb.sign * (s.pressure_drop[mb.branch] - s.fan_pressure[mb.branch] -
                                  s.natural_pressure[mb.branch]);
            }
            CHECK(std::abs(sum) < 1e-2);
        }
        // The pressure found at each junction agrees with every airway's drop.
        auto p = bw::junction_pressures(n, s);
        for (std::size_t b = 0; b < n.branches().size(); ++b) {
            const auto& br = n.branch(b);
            double gain = s.fan_pressure[b] + s.natural_pressure[b] - s.pressure_drop[b];
            CHECK(p[br.to] - p[br.from] == Approx(gain).margin(1e-2));
        }
    }
}

TEST_CASE("the air goes the same way whatever order the airways are listed in", "[properties]") {
    std::mt19937 rng(17);
    for (int trial = 0; trial < 40; ++trial) {
        INFO("trial " << trial);
        auto n = random_mine(rng, 6, 5);
        auto s = bw::solve(n);
        // Rebuild with the airways reversed in order; the mesh choice changes, the answer not.
        bw::Network r;
        r.add_fan(n.fan(0));
        for (const auto& j : n.junctions()) {
            r.add_junction(j);
        }
        for (std::size_t b = n.branches().size(); b-- > 0;) {
            r.add_branch(n.branch(b));
        }
        auto t = bw::solve(r);
        std::size_t count = n.branches().size();
        for (std::size_t b = 0; b < count; ++b) {
            CHECK(t.quantity[count - 1 - b] == Approx(s.quantity[b]).margin(1e-5));
        }
    }
}

TEST_CASE("the fan laws round trip", "[properties]") {
    auto c = bw::FanCurve::fit(support::main_fan_points());
    std::mt19937 rng(5);
    std::uniform_real_distribution<double> ratio(0.5, 1.5);
    std::uniform_real_distribution<double> rho(0.9, 1.3);
    std::uniform_real_distribution<double> q(40.0, 240.0);
    for (int i = 0; i < 100; ++i) {
        double n = ratio(rng);
        double d = rho(rng);
        auto scaled = c.scaled(n, d);
        auto back = scaled.scaled(1.0 / n, 1.2);
        double x = q(rng);
        CHECK(back.pressure(x) == Approx(c.pressure(x)).epsilon(1e-9));
        // Quantity with speed, pressure with density and the square of speed.
        CHECK(scaled.pressure(n * x) == Approx(d / 1.2 * n * n * c.pressure(x)).epsilon(1e-9));
    }
}

TEST_CASE("a duct never delivers more than its fan passes", "[properties]") {
    std::mt19937 rng(99);
    std::uniform_real_distribution<double> length(50.0, 1500.0);
    std::uniform_real_distribution<double> diameter(0.5, 1.4);
    std::uniform_real_distribution<double> leak(0.0, 0.3);
    std::uniform_real_distribution<double> face(1.0, 20.0);
    for (int i = 0; i < 100; ++i) {
        bw::duct::Duct d;
        d.length = length(rng);
        d.diameter = diameter(rng);
        d.leakage = leak(rng);
        auto duty = bw::duct::for_face(d, face(rng));
        CHECK(duty.fan_quantity >= duty.face_quantity);
        CHECK(duty.efficiency() <= 1.0);
        CHECK(duty.stations.front().pressure == Approx(duty.fan_pressure));
        CHECK(duty.stations.back().quantity == Approx(duty.face_quantity));
    }
}

TEST_CASE("Newton's method agrees with Hardy Cross on random mines", "[properties]") {
    std::mt19937 rng(424242);
    bw::SolveOptions newton;
    newton.method = bw::Method::newton;
    int fewer = 0;
    for (int trial = 0; trial < 60; ++trial) {
        INFO("trial " << trial);
        auto n = random_mine(rng, 8 + trial % 10, 6 + trial % 7);
        auto hc = bw::solve(n);
        auto nr = bw::solve(n, newton);
        // Hardy Cross stops when each pass moves the air little, which on a slowly settling
        // network can leave it further from the answer than its last step; hold it tighter to
        // compare.
        bw::SolveOptions tight;
        tight.tolerance = 1e-11;
        auto exact = bw::solve(n, tight);
        for (std::size_t b = 0; b < n.branches().size(); ++b) {
            CHECK(nr.quantity[b] == Approx(exact.quantity[b]).margin(1e-5));
        }
        fewer += nr.iterations < hc.iterations ? 1 : 0;
    }
    // Where meshes share airways Newton settles in fewer passes nearly every time.
    CHECK(fewer > 50);
}
