#include "bratticeworks/regulator.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

namespace regulator = bw::regulator;
using Catch::Approx;

TEST_CASE("a small hole throttles hard", "[regulator]") {
    // 20 m^3/s through a 1 m^2 hole in a 20 m^2 airway.
    double jet = 20.0 / 0.65;
    double p = 0.6 * (jet - 1.0) * (jet - 1.0);
    CHECK(regulator::pressure(1.0, 20.0, 20.0) == Approx(p));
    CHECK(regulator::pressure(0.5, 20.0, 20.0) > regulator::pressure(1.0, 20.0, 20.0));
    // The square law: double the air, four times the drop.
    CHECK(regulator::pressure(1.0, 20.0, 40.0) == Approx(4.0 * p));
    // Thinner air drops less.
    CHECK(regulator::pressure(1.0, 20.0, 20.0, 1.0) == Approx(p / 1.2));
}

TEST_CASE("the opening is found from the pressure it has to take", "[regulator]") {
    for (double p : {5.0, 50.0, 296.1, 1500.0}) {
        double a = regulator::opening(p, 20.0, 60.0);
        INFO(p);
        CHECK(a < 20.0);
        CHECK(regulator::pressure(a, 20.0, 60.0) == Approx(p).epsilon(1e-9));
    }
    // No pressure to take means no regulator.
    CHECK(regulator::opening(0.0, 20.0, 60.0) == 20.0);
    CHECK(regulator::opening(-10.0, 20.0, 60.0) == 20.0);
    CHECK(regulator::opening(100.0, 20.0, 0.0) == 20.0);
    // The sign of the flow does not change the hole.
    CHECK(regulator::opening(100.0, 20.0, -60.0) == Approx(regulator::opening(100.0, 20.0, 60.0)));
}

TEST_CASE("an opening from a resistance matches one from a pressure", "[regulator]") {
    double r = 0.08224;
    double q = 60.0;
    CHECK(regulator::opening_for_resistance(r, 20.0) ==
          Approx(regulator::opening(r * q * q, 20.0, q)));
    CHECK(regulator::opening_for_resistance(0.0, 20.0) == 20.0);
}

TEST_CASE("openings that cannot be cut are refused", "[regulator]") {
    CHECK_THROWS_AS(regulator::pressure(20.0, 20.0, 10.0), bw::InputError);
    CHECK_THROWS_AS(regulator::pressure(0.0, 20.0, 10.0), bw::InputError);
    CHECK_THROWS_AS(regulator::pressure(1.0, -2.0, 10.0), bw::InputError);
    CHECK_THROWS_AS(regulator::opening(10.0, 0.0, 10.0), bw::InputError);
    CHECK_THROWS_AS(regulator::opening_for_resistance(0.1, 0.0), bw::InputError);
}
