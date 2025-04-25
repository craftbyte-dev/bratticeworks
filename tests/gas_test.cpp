#include "bratticeworks/gas.hpp"

#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

namespace gas = bw::gas;
using Catch::Approx;

TEST_CASE("methane is diluted below its limit", "[gas]") {
    // Half a cubic metre a second of methane, held to one percent with clean intake air.
    double q = gas::dilution_quantity(0.5, 0.01);
    CHECK(q == Approx(49.5));
    CHECK(gas::concentration(0.5, q) == Approx(0.01));
    // Intake air that already carries a tenth of a percent needs more.
    double dirty = gas::dilution_quantity(0.5, 0.01, 0.001);
    CHECK(dirty == Approx(0.5 * 0.99 / 0.009));
    CHECK(gas::concentration(0.5, dirty, 0.001) == Approx(0.01));
    CHECK(gas::dilution_quantity(0.0, 0.01) == 0.0);
}

TEST_CASE("dilution that cannot be done is refused", "[gas]") {
    CHECK_THROWS_AS(gas::dilution_quantity(0.5, 0.01, 0.01), bw::InputError);
    CHECK_THROWS_AS(gas::dilution_quantity(0.5, 1.5), bw::InputError);
    CHECK_THROWS_AS(gas::dilution_quantity(-0.5, 0.01), bw::InputError);
    CHECK_THROWS_AS(gas::concentration(0.0, 0.0), bw::InputError);
    CHECK_THROWS_AS(gas::concentration(0.1, 10.0, -0.1), bw::InputError);
}

TEST_CASE("the layering number tells whether methane lies along the roof", "[gas]") {
    double flux = 9.81 * 0.445 * 0.1 / 5.0;
    CHECK(gas::layering_number(1.0, 0.1, 5.0) == Approx(1.0 / std::cbrt(flux)));
    CHECK(gas::layering_number(1.0, 0.1, 5.0) == Approx(2.254).epsilon(1e-3));
    double u = gas::layering_velocity(5.0, 0.1, 5.0);
    CHECK(gas::layering_number(u, 0.1, 5.0) == Approx(5.0));
    // A bigger feeder needs faster air to keep the same layering number.
    CHECK(gas::layering_velocity(5.0, 0.4, 5.0) == Approx(u * std::cbrt(4.0)));
    CHECK_THROWS_AS(gas::layering_number(1.0, 0.0, 5.0), bw::InputError);
    CHECK_THROWS_AS(gas::layering_number(1.0, 0.1, 0.0), bw::InputError);
    CHECK_THROWS_AS(gas::layering_velocity(0.0, 0.1, 5.0), bw::InputError);
}

TEST_CASE("diesel fleets need air for every kilowatt", "[gas]") {
    std::vector<double> fleet{120.0, 250.0, 180.0};
    CHECK(gas::diesel_quantity(fleet) == Approx(33.0));
    CHECK(gas::diesel_quantity(fleet, 0.05) == Approx(27.5));
    // The loader at full rating, the truck at three quarters and the utility vehicle at half.
    CHECK(gas::diesel_quantity(fleet, 0.06, gas::Fleet::weighted) == Approx(445.0 * 0.06));
    CHECK(gas::diesel_quantity(std::vector<double>{}) == 0.0);
    CHECK_THROWS_AS(gas::diesel_quantity(std::vector<double>{-5.0}), bw::InputError);
    CHECK_THROWS_AS(gas::diesel_quantity(fleet, 0.0), bw::InputError);
}

TEST_CASE("blasting fumes clear from a heading", "[gas]") {
    // 2000 ppm after the blast in a 1200 m^3 heading swept by 4 m^3/s, cleared to 25 ppm.
    double t = gas::clearance_time(2000e-6, 25e-6, 1200.0, 4.0);
    CHECK(t == Approx(300.0 * std::log(80.0)));
    CHECK(gas::fumes_after(2000e-6, 1200.0, 4.0, t) == Approx(25e-6));
    CHECK(gas::fumes_after(2000e-6, 1200.0, 4.0, 0.0) == 2000e-6);
    // Twice the air clears it in half the time.
    CHECK(gas::clearance_time(2000e-6, 25e-6, 1200.0, 8.0) == Approx(t / 2));
    CHECK(gas::clearance_time(25e-6, 25e-6, 1200.0, 4.0) == 0.0);
    CHECK_THROWS_AS(gas::clearance_time(10e-6, 25e-6, 1200.0, 4.0), bw::InputError);
    CHECK_THROWS_AS(gas::clearance_time(2000e-6, 25e-6, 1200.0, 0.0), bw::InputError);
    CHECK_THROWS_AS(gas::clearance_time(2000e-6, 0.0, 1200.0, 4.0), bw::InputError);
    CHECK_THROWS_AS(gas::fumes_after(2000e-6, 0.0, 4.0, 10.0), bw::InputError);
}
