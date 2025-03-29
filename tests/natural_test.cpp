// Natural ventilation: air driven by the difference in density between the shafts.

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/error.hpp"
#include "bratticeworks/network_reader.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/solver.hpp"
#include "bratticeworks/units.hpp"
#include "support.hpp"

using Catch::Approx;
using support::edge;

namespace {

/// Two 500 m shafts with no fan: cold air going down one, warm air coming up the other.
bw::Network chimney(double down_density, double up_density) {
    bw::Network n;
    auto dc = n.add_junction({"DC", 0, true});
    auto uc = n.add_junction({"UC", 0, true});
    auto a = n.add_junction({"A", -500, false});
    auto b = n.add_junction({"B", -500, false});
    auto down = edge("down", dc, a, 0.05);
    down.density = down_density;
    n.add_branch(down);
    n.add_branch(edge("level", a, b, 0.1));
    auto up = edge("up", b, uc, 0.05);
    up.density = up_density;
    n.add_branch(up);
    return n;
}

}  // namespace

TEST_CASE("dense air down one shaft and light air up the other drives a flow", "[natural]") {
    auto n = chimney(1.25, 1.10);
    double nvp = (1.25 - 1.10) * bw::units::gravity * 500;
    auto s = bw::solve(n);
    REQUIRE(s.meshes.size() == 1);
    CHECK(bw::natural_ventilation(n, s.meshes[0]) == Approx(nvp));
    CHECK(s.quantity[1] == Approx(std::sqrt(nvp / 0.2)).epsilon(1e-6));
}

TEST_CASE("the warm shaft becomes the downcast when the air outside is warmer", "[natural]") {
    // A summer night reversal: the shaft that usually upcasts now holds the denser air.
    auto s = bw::solve(chimney(1.10, 1.25));
    CHECK(s.quantity[1] < 0);
}

TEST_CASE("air as dense as the outside air gives no natural pressure", "[natural]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        CHECK(n.natural_pressure(i) == 0.0);
        CHECK(n.density_in(i) == 1.2);
    }
    // Level airways carry none however light their air.
    auto c = chimney(1.25, 1.10);
    CHECK(c.natural_pressure(1) == 0.0);
}

TEST_CASE("each shaft is measured against the outside air", "[natural]") {
    auto n = chimney(1.2, 1.2);
    n.outside_density = 1.3;
    // Both shafts are lighter than the outside, so each pulls the same and they cancel.
    CHECK(n.natural_pressure(0) == Approx(-0.1 * bw::units::gravity * 500));
    CHECK(n.natural_pressure(2) == Approx(0.1 * bw::units::gravity * 500));
    auto s = bw::solve(n);
    CHECK(std::abs(s.quantity[1]) < 1e-6);
}

TEST_CASE("natural ventilation helps or hinders the main fan", "[natural]") {
    auto with_fan = [](double down, double up) {
        auto n = support::single_loop(0.01, 0.03, 0.01);
        n.branch(0).density = down;
        n.branch(2).density = up;
        return bw::solve(n).quantity[1];
    };
    CHECK(with_fan(1.2, 1.2) == Approx(200.0).epsilon(1e-6));
    CHECK(with_fan(1.25, 1.15) > 200.0);
    CHECK(with_fan(1.15, 1.25) < 200.0);
}

TEST_CASE("junction pressures carry the natural pressure", "[natural]") {
    auto n = chimney(1.25, 1.10);
    auto s = bw::solve(n);
    auto p = bw::junction_pressures(n, s);
    // The foot of the downcast stands above the outside air at its depth by what the column of
    // denser air adds, less the shaft's own drop.
    double gain = 0.05 * bw::units::gravity * 500;
    CHECK(p[2] == Approx(gain - s.pressure_drop[0]).epsilon(1e-6));
    CHECK(p[3] == Approx(p[2] - s.pressure_drop[1]).epsilon(1e-6));
}

TEST_CASE("densities are read from the network file", "[natural]") {
    auto n = bw::read_network(R"([network]
density = 1.2
outside = 1.24
[junctions]
DC 0 surface
UC 0 surface
A -500
[airways]
down DC A r=0.05 density=1.25
up   A UC r=0.05 density=1.1
)");
    CHECK(n.outside_density == 1.24);
    CHECK(n.branch(0).density == 1.25);
    CHECK(n.density_in(1) == 1.1);
    CHECK_THROWS_WITH(bw::read_network("[junctions]\nA 0 surface\nB -5\n[airways]\n1 A B r=1 "
                                       "density=0\n"),
                      Catch::Matchers::ContainsSubstring("density must be positive"));
    CHECK_THROWS_WITH(bw::read_network("[network]\noutside = x\n"),
                      Catch::Matchers::ContainsSubstring("outside density 'x' is not a number"));
    bw::Network bad;
    bad.add_junction({"A", 0, true});
    bad.add_junction({"B", -10, false});
    auto b = edge("1", 0, 1, 1.0);
    b.density = -1.0;
    CHECK_THROWS_AS(bad.add_branch(b), bw::InputError);
}
