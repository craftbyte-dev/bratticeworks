#include "bratticeworks/traverse.hpp"

#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

namespace traverse = bw::traverse;
using Catch::Approx;

TEST_CASE("anemometer readings are calibrated", "[traverse]") {
    CHECK(traverse::calibrated(2.0, {}) == 2.0);
    CHECK(traverse::calibrated(2.0, {0.08, 1.03}) == Approx(2.14));
}

TEST_CASE("a moving traverse is corrected for the observer", "[traverse]") {
    // In a 20 m^2 drive the observer's 0.4 m^2 speeds the air by two percent.
    CHECK(traverse::observer_corrected(2.5, 20.0) == Approx(2.45));
    CHECK(traverse::observer_corrected(2.5, 20.0, 0.0) == 2.5);
    CHECK_THROWS_AS(traverse::observer_corrected(2.5, 0.3), bw::InputError);
    CHECK_THROWS_AS(traverse::observer_corrected(2.5, 20.0, -1.0), bw::InputError);
}

TEST_CASE("a fixed point traverse is averaged", "[traverse]") {
    std::vector<double> grid{2.1, 2.4, 2.6, 2.3, 1.9, 2.2, 2.5, 2.4, 2.0};
    CHECK(traverse::fixed_point_mean(grid) == Approx(20.4 / 9));
    CHECK_THROWS_AS(traverse::fixed_point_mean(std::vector<double>{}), bw::InputError);
}

TEST_CASE("smoke clouds and pitot tubes", "[traverse]") {
    // Smoke over 30 m in 45 s: 0.667 m/s on the centre line, 0.533 m/s across the airway.
    CHECK(traverse::smoke(30.0, 45.0) == Approx(0.8 * 30.0 / 45.0));
    CHECK(traverse::smoke(30.0, 45.0, 1.0) == Approx(30.0 / 45.0));
    CHECK_THROWS_AS(traverse::smoke(30.0, 0.0), bw::InputError);
    CHECK_THROWS_AS(traverse::smoke(-1.0, 10.0), bw::InputError);
    // 15 Pa of velocity pressure is 5 m/s in standard air.
    CHECK(traverse::pitot(15.0) == Approx(5.0));
    CHECK(traverse::pitot(15.0, 1.0) == Approx(std::sqrt(30.0)));
    CHECK(traverse::pitot(0.0) == 0.0);
    CHECK_THROWS_AS(traverse::pitot(-2.0), bw::InputError);
}
