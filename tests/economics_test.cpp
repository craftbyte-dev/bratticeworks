#include "bratticeworks/economics.hpp"

#include <cmath>
#include <numbers>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/error.hpp"

namespace econ = bw::economics;
using Catch::Approx;

TEST_CASE("capital recovery spreads a sum over the years", "[economics]") {
    // 8 percent over 15 years is about 11.7 percent a year.
    CHECK(econ::capital_recovery(0.08, 15) == Approx(0.116830).epsilon(1e-5));
    CHECK(econ::capital_recovery(0.0, 10) == Approx(0.1));
    CHECK(econ::capital_recovery(0.1, 1) == Approx(1.1));
    CHECK_THROWS_AS(econ::capital_recovery(0.08, 0), bw::InputError);
}

TEST_CASE("an airway's cost follows from its size", "[economics]") {
    econ::Costs c;
    econ::Shape square;
    auto o = econ::cost(25.0, 100.0, 1000.0, 0.012, square, c);
    // A 5 by 5 drive.
    CHECK(o.perimeter == Approx(20.0));
    CHECK(o.resistance ==
          Approx(bw::airway::resistance(0.012, 1000, bw::airway::rectangular(5, 5))));
    CHECK(o.pressure == Approx(o.resistance * 1e4));
    CHECK(o.air_power == Approx(o.pressure * 0.1));
    CHECK(o.capital == Approx(80.0 * 25 * 1000 * econ::capital_recovery(0.08, 15)));
    CHECK(o.operating == Approx(o.air_power / 0.7 * 8760 * 0.12));
    CHECK(o.total() == Approx(o.capital + o.operating));
    // A wide drive has more perimeter for its area.
    econ::Shape wide;
    wide.aspect = 2.0;
    CHECK(econ::cost(25.0, 100.0, 1000.0, 0.012, wide, c).perimeter > o.perimeter);
    econ::Shape shaft;
    shaft.circular = true;
    auto round = econ::cost(25.0, 100.0, 1000.0, 0.012, shaft, c);
    CHECK(round.perimeter ==
          Approx(bw::airway::circular(std::sqrt(100.0 / std::numbers::pi)).perimeter));
}

TEST_CASE("the optimum balances driving against ventilating", "[economics]") {
    econ::Costs c;
    econ::Shape square;
    auto best = econ::optimum(100.0, 1000.0, 0.012, square, c);
    CHECK(best.area > 5.0);
    CHECK(best.area < 100.0);
    // Either side of the optimum costs more.
    CHECK(econ::cost(best.area * 0.9, 100.0, 1000.0, 0.012, square, c).total() > best.total());
    CHECK(econ::cost(best.area * 1.1, 100.0, 1000.0, 0.012, square, c).total() > best.total());
    // Dearer power makes a bigger airway worth driving; dearer rock a smaller one.
    econ::Costs power = c;
    power.energy = 0.3;
    CHECK(econ::optimum(100.0, 1000.0, 0.012, square, power).area > best.area);
    econ::Costs rock = c;
    rock.excavation = 200.0;
    CHECK(econ::optimum(100.0, 1000.0, 0.012, square, rock).area < best.area);
    // The length cancels: both costs grow with it in proportion.
    CHECK(econ::optimum(100.0, 3000.0, 0.012, square, c).area == Approx(best.area).epsilon(1e-6));
}

TEST_CASE("unusable sizing questions are refused", "[economics]") {
    econ::Costs c;
    econ::Shape s;
    CHECK_THROWS_AS(econ::cost(0.0, 100.0, 1000.0, 0.012, s, c), bw::InputError);
    CHECK_THROWS_AS(econ::cost(25.0, 0.0, 1000.0, 0.012, s, c), bw::InputError);
    CHECK_THROWS_AS(econ::optimum(100.0, 1000.0, 0.012, s, c, 10.0, 5.0), bw::InputError);
    econ::Costs magic = c;
    magic.fan_efficiency = 1.5;
    CHECK_THROWS_AS(econ::optimum(100.0, 1000.0, 0.012, s, magic), bw::InputError);
    econ::Costs brief = c;
    brief.years = 0;
    CHECK_THROWS_AS(econ::optimum(100.0, 1000.0, 0.012, s, brief), bw::InputError);
    econ::Shape flat;
    flat.aspect = 0;
    CHECK_THROWS_AS(econ::optimum(100.0, 1000.0, 0.012, flat, c), bw::InputError);
}
