#include "bratticeworks/units.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

namespace units = bw::units;
using Catch::Approx;

TEST_CASE("airflow converts between cfm and cubic metres per second", "[units]") {
    // 100,000 cfm is a common main fan duty and comes to a little over 47 m^3/s.
    CHECK(units::cubic_metres_per_second(100000.0) == Approx(47.1947).epsilon(1e-5));
    CHECK(units::cubic_feet_per_minute(1.0) == Approx(2118.88).epsilon(1e-5));
    CHECK(units::cubic_feet_per_minute(units::cubic_metres_per_second(12345.0)) == Approx(12345.0));
}

TEST_CASE("water gauge converts to pascals", "[units]") {
    CHECK(units::pascals_from_inches(1.0) == Approx(249.0889));
    CHECK(units::inches_of_water(2490.889) == Approx(10.0));
}

TEST_CASE("lengths, areas and velocities convert", "[units]") {
    CHECK(units::metres(1000.0) == Approx(304.8));
    CHECK(units::feet(units::metres(17.0)) == Approx(17.0));
    CHECK(units::square_metres(100.0) == Approx(9.290304));
    CHECK(units::square_feet(units::square_metres(64.0)) == Approx(64.0));
    // 500 feet per minute is the old minimum for a face and is about 2.54 m/s.
    CHECK(units::metres_per_second(500.0) == Approx(2.54));
    CHECK(units::feet_per_minute(2.54) == Approx(500.0));
}

TEST_CASE("air density converts from pounds per cubic foot", "[units]") {
    // Standard air of 0.075 lb/ft^3 is the imperial counterpart of 1.2 kg/m^3.
    CHECK(units::kilograms_per_cubic_metre(0.075) == Approx(1.2014).epsilon(1e-4));
    CHECK(units::pounds_per_cubic_foot(1.2) == Approx(0.07491).epsilon(1e-4));
}

TEST_CASE("resistance converts between practical units and N s2 per m8", "[units]") {
    // One inch of water at one thousand cfm.
    double one_pu = units::resistance_si(1.0);
    CHECK(one_pu == Approx(1118.3).epsilon(1e-4));
    double q = units::cubic_metres_per_second(1000.0);
    CHECK(one_pu * q * q == Approx(units::pascals_from_inches(1.0)));
    CHECK(units::practical_units(one_pu) == Approx(1.0));
}

TEST_CASE("imperial friction factors convert to kilograms per cubic metre", "[units]") {
    // The tables give 1 lbf min^2/ft^4 as 1.855e6 kg/m^3, so 100e-10 is 0.01855.
    CHECK(units::friction_factor_si(100.0) == Approx(0.01855).epsilon(1e-3));
    CHECK(units::friction_factor_imperial(0.012) == Approx(64.68).epsilon(1e-3));
    CHECK(units::friction_factor_imperial(units::friction_factor_si(37.0)) == Approx(37.0));
}

TEST_CASE("temperatures convert", "[units]") {
    CHECK(units::celsius(212.0) == Approx(100.0));
    CHECK(units::celsius(-40.0) == Approx(-40.0));
    CHECK(units::fahrenheit(27.0) == Approx(80.6));
}

TEST_CASE("unit systems are read by name", "[units]") {
    CHECK(units::parse_system("Metric") == units::System::metric);
    CHECK(units::parse_system("SI") == units::System::metric);
    CHECK(units::parse_system("IMPERIAL") == units::System::imperial);
    CHECK_FALSE(units::parse_system("cgs").has_value());
    CHECK_FALSE(units::parse_system("").has_value());
}

TEST_CASE("constants hold their customary values", "[units]") {
    CHECK(units::gravity == 9.81);
    CHECK(units::standard_density == 1.2);
    // Dry air at 0 C and one standard atmosphere comes out near 1.292 kg/m^3.
    double rho = 101325.0 / (units::dry_air_gas_constant * units::kelvin_offset);
    CHECK(rho == Approx(1.2923).epsilon(1e-4));
}

TEST_CASE("power converts between horsepower and kilowatts", "[units]") {
    CHECK(units::kilowatts(1000.0) == Approx(745.7).epsilon(1e-4));
    CHECK(units::horsepower(units::kilowatts(250.0)) == Approx(250.0));
}
