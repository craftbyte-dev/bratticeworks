#include "bratticeworks/column.hpp"

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"
#include "bratticeworks/units.hpp"

namespace column = bw::column;
using Catch::Approx;

TEST_CASE("falling air warms by about a degree every hundred metres", "[column]") {
    CHECK(column::adiabatic_lapse() == Approx(0.009761).epsilon(1e-4));
}

TEST_CASE("the barometric formula gives the pressure at depth", "[column]") {
    // A kilometre of air at 25 C adds about twelve percent to the pressure.
    double p = column::pressure_at_depth(100000.0, 1000.0, 25.0);
    CHECK(p == Approx(100000.0 * std::exp(9810.0 / (287.04 * 298.15))));
    CHECK(p == Approx(112146).epsilon(1e-4));
}

TEST_CASE("an adiabatic downcast", "[column]") {
    auto c = column::adiabatic(100000.0, 20.0, 1000.0);
    CHECK(c.depth == 1000.0);
    CHECK(c.bottom_temperature == Approx(29.761).epsilon(1e-4));
    CHECK(c.bottom_pressure == Approx(112152).epsilon(1e-4));
    // Close to the barometric formula at the mean temperature of the shaft.
    double mean_t = 0.5 * (c.top_temperature + c.bottom_temperature);
    CHECK(c.bottom_pressure ==
          Approx(column::pressure_at_depth(100000.0, 1000.0, mean_t)).epsilon(1e-4));
    // The weight of the column over its height.
    CHECK(c.mean_density == Approx((c.bottom_pressure - 1e5) / 9810.0));
    CHECK(c.mean_density == Approx(1.2387).epsilon(1e-3));
}

TEST_CASE("a column with a known temperature at the foot", "[column]") {
    auto even = column::measured(95000.0, 18.0, 18.0, 600.0);
    CHECK(even.bottom_pressure == Approx(column::pressure_at_depth(95000.0, 600.0, 18.0)));
    // Warmer air is lighter, so the pressure at the foot is lower.
    auto warm = column::measured(95000.0, 18.0, 30.0, 600.0);
    CHECK(warm.bottom_pressure < even.bottom_pressure);
    CHECK(warm.mean_density < even.mean_density);
}

TEST_CASE("natural ventilation between two shafts", "[column]") {
    // Cold winter air in the downcast and warm wet return air in the upcast.
    auto down = column::adiabatic(100000.0, 2.0, 800.0);
    auto up = column::measured(100000.0, 24.0, 28.0, 800.0);
    double nvp = column::natural_pressure(down, up);
    CHECK(nvp > 0);
    CHECK(nvp == Approx((down.mean_density - up.mean_density) * bw::units::gravity * 800.0));
    CHECK(column::natural_pressure(up, down) == Approx(-nvp));
    auto shallow = column::adiabatic(100000.0, 2.0, 400.0);
    CHECK_THROWS_AS(column::natural_pressure(shallow, up), bw::InputError);
}

TEST_CASE("virgin rock warms with depth", "[column]") {
    CHECK(column::rock_temperature(18.0, 2.5, 1500.0) == Approx(55.5));
    CHECK(column::rock_temperature(18.0, 2.5, 0.0) == 18.0);
    CHECK_THROWS_AS(column::rock_temperature(18.0, 2.5, -10.0), bw::InputError);
}

TEST_CASE("impossible columns are refused", "[column]") {
    CHECK_THROWS_AS(column::pressure_at_depth(0.0, 100.0, 20.0), bw::InputError);
    CHECK_THROWS_AS(column::pressure_at_depth(1e5, 0.0, 20.0), bw::InputError);
    CHECK_THROWS_AS(column::pressure_at_depth(1e5, 100.0, -300.0), bw::InputError);
    CHECK_THROWS_AS(column::adiabatic(1e5, 20.0, -5.0), bw::InputError);
    CHECK_THROWS_AS(column::measured(1e5, 20.0, -280.0, 100.0), bw::InputError);
}
