#include "bratticeworks/shock.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/error.hpp"

namespace shock = bw::shock;
using Catch::Approx;

TEST_CASE("bends lose less the wider they are swept", "[shock]") {
    CHECK(shock::bend(90, 0.0) == Approx(1.2));
    CHECK(shock::bend(90, 1.0) == Approx(0.32));
    // Between the tabulated ratios the factor is interpolated.
    CHECK(shock::bend(90, 0.75) == Approx(0.435));
    // Beyond the table the factor levels off.
    CHECK(shock::bend(90, 10.0) == Approx(0.18));
    CHECK(shock::bend(45, 0.0) == Approx(0.6));
    CHECK(shock::bend(180, 1.0) == Approx(0.64));
    CHECK(shock::bend(90, 0.1) > shock::bend(90, 0.2));
}

TEST_CASE("impossible bends are refused", "[shock]") {
    CHECK_THROWS_AS(shock::bend(0, 1.0), bw::InputError);
    CHECK_THROWS_AS(shock::bend(200, 1.0), bw::InputError);
    CHECK_THROWS_AS(shock::bend(90, -0.5), bw::InputError);
}

TEST_CASE("changes of area", "[shock]") {
    // Borda-Carnot: a doubling of area loses a quarter of the upstream velocity pressure.
    CHECK(shock::expansion(10, 20) == Approx(0.25));
    CHECK(shock::expansion(10, 10) == 0.0);
    CHECK(shock::contraction(20, 10) == Approx(0.25));
    CHECK(shock::contraction(20, 20) == 0.0);
    CHECK_THROWS_AS(shock::expansion(20, 10), bw::InputError);
    CHECK_THROWS_AS(shock::contraction(10, 20), bw::InputError);
    CHECK_THROWS_AS(shock::expansion(0, 10), bw::InputError);
}

TEST_CASE("an object in the airway", "[shock]") {
    // A car taking a fifth of the airway with a drag coefficient of one.
    CHECK(shock::obstruction(4.0, 20.0, 1.0) == Approx(0.2 / (0.8 * 0.8 * 0.8)));
    CHECK(shock::obstruction(4.0, 20.0) == Approx(1.2 * 0.2 / 0.512));
    CHECK_THROWS_AS(shock::obstruction(20.0, 20.0), bw::InputError);
    CHECK_THROWS_AS(shock::obstruction(-1.0, 20.0), bw::InputError);
}

TEST_CASE("shock factors become resistances and equivalent lengths", "[shock]") {
    // X = 1 at 20 m^2 and standard density.
    CHECK(shock::resistance(1.0, 20.0) == Approx(1.2 / 800.0));
    CHECK(shock::resistance(1.0, 20.0, 1.0) == Approx(1.0 / 800.0));
    CHECK_THROWS_AS(shock::resistance(1.0, 0.0), bw::InputError);

    auto s = bw::airway::rectangular(5.0, 4.0);
    double le = shock::equivalent_length(1.2, s.area, s.perimeter, 0.012);
    CHECK(le == Approx(1.2 * 1.2 * 20.0 / (2 * 0.012 * 18.0)));
    // The equivalent length carries the same resistance as the shock itself.
    CHECK(bw::airway::resistance(0.012, le, s) == Approx(shock::resistance(1.2, s.area)));
}

TEST_CASE("shocks are read from text", "[shock]") {
    CHECK(shock::parse("entry").factor == 0.5);
    CHECK(shock::parse("EXIT").factor == 1.0);
    auto b = shock::parse("bend 90 0.5");
    CHECK(b.factor == Approx(0.55));
    CHECK(b.area == 0);
    CHECK(b.description == "bend 90 r/w 0.5");
    auto e = shock::parse("expansion 12 24");
    CHECK(e.factor == Approx(0.25));
    CHECK(e.area == 12);
    auto c = shock::parse("contraction 24 12");
    CHECK(c.factor == Approx(0.25));
    CHECK(c.area == 12);
    auto o = shock::parse("obstruction 3.5 18 0.9");
    CHECK(o.factor == Approx(shock::obstruction(3.5, 18, 0.9)));
    CHECK(o.area == 18);
    CHECK(shock::parse("obstruction 3.5 18").factor == Approx(shock::obstruction(3.5, 18)));
}

TEST_CASE("unreadable shocks are refused", "[shock]") {
    for (const char* bad : {"", "elbow 90", "bend 90", "bend ninety 1", "entry 3", "expansion 12",
                            "obstruction 3", "contraction 10 20"}) {
        INFO(bad);
        CHECK_THROWS_AS(shock::parse(bad), bw::InputError);
    }
}
