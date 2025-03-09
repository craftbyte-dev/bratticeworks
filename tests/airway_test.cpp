#include "bratticeworks/airway.hpp"

#include <numbers>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

namespace airway = bw::airway;
using Catch::Approx;

TEST_CASE("sections of driven shapes", "[airway]") {
    auto r = airway::rectangular(5.0, 4.0);
    CHECK(r.area == Approx(20.0));
    CHECK(r.perimeter == Approx(18.0));

    // 1.5 m of wall under a 2.5 m radius arch.
    auto a = airway::arched(5.0, 4.0);
    CHECK(a.area == Approx(7.5 + std::numbers::pi * 6.25 / 2));
    CHECK(a.perimeter == Approx(8.0 + std::numbers::pi * 2.5));

    // A drive exactly as high as half its width is all arch.
    auto semi = airway::arched(4.0, 2.0);
    CHECK(semi.area == Approx(std::numbers::pi * 2.0));

    auto c = airway::circular(6.0);
    CHECK(c.area == Approx(28.2743).epsilon(1e-5));
    CHECK(c.perimeter == Approx(18.8496).epsilon(1e-5));
}

TEST_CASE("sections are read from text", "[airway]") {
    auto r = airway::parse_section("rect 5.0x4.2");
    CHECK(r.area == Approx(21.0));
    auto a = airway::parse_section("ARCH 5.5X4");
    CHECK(a.area == Approx(airway::arched(5.5, 4.0).area));
    CHECK(airway::parse_section("circle 6.1").perimeter == Approx(std::numbers::pi * 6.1));
    auto s = airway::parse_section("area 18.5 per 17.2");
    CHECK(s.area == 18.5);
    CHECK(s.perimeter == 17.2);
}

TEST_CASE("sections that cannot exist are refused", "[airway]") {
    for (const char* bad :
         {"", "rect 5", "rect 5x", "rect ax4", "rect 5x-4", "oval 3x2", "circle", "circle -2",
          "arch 6x2", "area 10 per 5", "area 10 5", "rect 5x4 extra"}) {
        INFO(bad);
        CHECK_THROWS_AS(airway::parse_section(bad), bw::InputError);
    }
    CHECK_THROWS_AS(airway::rectangular(0.0, 3.0), bw::InputError);
    CHECK_THROWS_AS(airway::circular(-1.0), bw::InputError);
}

TEST_CASE("the friction factor table runs from smooth to rough", "[airway]") {
    auto all = airway::linings();
    REQUIRE(all.size() >= 8);
    for (std::size_t i = 1; i < all.size(); ++i) {
        CHECK(all[i - 1].friction_factor < all[i].friction_factor);
    }
    CHECK(airway::lining_friction_factor("Bolted") == 0.012);
    CHECK(airway::lining_friction_factor("concrete") == 0.004);
    CHECK_FALSE(airway::lining_friction_factor("velvet").has_value());
}

TEST_CASE("the Atkinson equation gives a resistance", "[airway]") {
    // A kilometre of bolted 5 by 4 drive.
    auto s = airway::rectangular(5.0, 4.0);
    double r = airway::resistance(0.012, 1000.0, s);
    CHECK(r == Approx(0.027));
    // Thinner air at depth or heat lowers the resistance in proportion.
    CHECK(airway::resistance(0.012, 1000.0, s, 1.0) == Approx(0.0225));
    CHECK(airway::friction_factor(r, 1000.0, s) == Approx(0.012));
    CHECK(airway::friction_factor(0.0225, 1000.0, s, 1.0) == Approx(0.012));
    // Halving the width of the drive cuts its perimeter from 18 to 13 m and its area to 10 m^2,
    // so the resistance rises by 13/18 times eight.
    double small = airway::resistance(0.012, 1000.0, airway::rectangular(2.5, 4.0));
    CHECK(small / r == Approx(8.0 * 13.0 / 18.0));
}

TEST_CASE("the square law runs both ways and keeps the sign of the flow", "[airway]") {
    CHECK(airway::pressure_drop(0.027, 50.0) == Approx(67.5));
    CHECK(airway::pressure_drop(0.027, -50.0) == Approx(-67.5));
    CHECK(airway::quantity(0.027, 67.5) == Approx(50.0));
    CHECK(airway::quantity(0.027, -67.5) == Approx(-50.0));
    CHECK(airway::quantity(0.027, 0.0) == 0.0);
    CHECK(airway::velocity(50.0, airway::rectangular(5.0, 4.0)) == Approx(2.5));
}

TEST_CASE("resistances combine in series and in parallel", "[airway]") {
    std::vector<double> rs{0.02, 0.03, 0.05};
    CHECK(airway::series(rs) == Approx(0.10));
    std::vector<double> twin{0.08, 0.08};
    CHECK(airway::parallel(twin) == Approx(0.02));
    // Splitting the same pressure: the flows through the branches add up.
    std::vector<double> uneven{0.01, 0.09};
    double rp = airway::parallel(uneven);
    double p = 100.0;
    CHECK(airway::quantity(rp, p) == Approx(airway::quantity(0.01, p) + airway::quantity(0.09, p)));
    std::vector<double> shorted{0.05, 0.0};
    CHECK(airway::parallel(shorted) == 0.0);
    CHECK_THROWS_AS(airway::parallel(std::vector<double>{}), bw::InputError);
}
