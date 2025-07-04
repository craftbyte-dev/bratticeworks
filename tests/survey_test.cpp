#include "bratticeworks/survey.hpp"

#include <cmath>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/air.hpp"
#include "bratticeworks/error.hpp"

using Catch::Approx;
using Catch::Matchers::ContainsSubstring;

namespace {

const char* const gauge_survey = R"([legs]
# airway  from  to    gauge Pa  m3/s
E1   S1  S2  drop=125.0 quantity=42.5 l=450 section="rect 5x4"
E2   S2  S3  drop=-80   quantity=-40 density=1.08
SH   S0  S1  drop=12    quantity=95

[survey]
name = Beacon Hill east side
date = 2025-04-12
density = 1.15
)";

}  // namespace

TEST_CASE("a survey sheet is read", "[survey]") {
    auto s = bw::read_survey(gauge_survey);
    CHECK(s.name == "Beacon Hill east side");
    CHECK(s.date == "2025-04-12");
    REQUIRE(s.legs.size() == 3);
    CHECK(s.legs[0].airway == "E1");
    CHECK(s.legs[0].line == 3);
    CHECK(s.legs[0].length == 450.0);
    CHECK(s.legs[0].section->area == 20.0);
    // The survey's density reaches legs read before it.
    CHECK(s.density_of(s.legs[0]) == 1.15);
    CHECK(s.density_of(s.legs[1]) == 1.08);
}

TEST_CASE("legs reduce to resistances and friction factors", "[survey]") {
    auto s = bw::read_survey(gauge_survey);
    auto r = bw::reduce(s);
    REQUIRE(r.size() == 3);
    double e1 = 125.0 / (42.5 * 42.5);
    CHECK(r[0].resistance == Approx(e1));
    CHECK(r[0].standard_resistance == Approx(e1 * 1.2 / 1.15));
    REQUIRE(r[0].friction_factor.has_value());
    // k = R A^3 / (L per), brought back to standard density.
    CHECK(*r[0].friction_factor == Approx(e1 * 8000.0 / (450.0 * 18.0) * 1.2 / 1.15));
    CHECK(r[0].velocity == Approx(42.5 / 20.0));
    // A leg measured against the way it was drawn reads both values negative.
    CHECK(r[1].resistance == Approx(80.0 / 1600.0));
    CHECK(r[1].standard_resistance == Approx(0.05 * 1.2 / 1.08));
    CHECK_FALSE(r[1].friction_factor.has_value());
    CHECK_FALSE(r[2].velocity.has_value());
}

TEST_CASE("a leg with no air gives no resistance", "[survey]") {
    bw::Survey s;
    bw::SurveyLeg l;
    l.airway = "dead";
    l.line = 7;
    l.frictional_drop = 3.0;
    s.legs.push_back(l);
    CHECK_THROWS_WITH(bw::reduce(s), "line 7: leg dead carried no air, so it gives no resistance");
}

TEST_CASE("errors in a survey sheet name their line", "[survey]") {
    auto fails = [](const std::string& text, const std::string& message) {
        INFO(text);
        CHECK_THROWS_WITH(bw::read_survey(text), ContainsSubstring(message));
    };
    fails("[legs]\nE1 S1 S2 drop=1\n",
          "line 2: leg E1 needs quantity=, velocity=, smoke= or pitot=");
    fails("[legs]\nE1 S1 S2 quantity=4\n",
          "line 2: leg E1 has no drop= and no barometer reading at S1");
    fails("[stations]\nS1 0 1e5\n[legs]\nE1 S1 S2 quantity=4\n", "no barometer reading at S2");
    fails("[stations]\nS1 0\n", "a station is a name, an elevation, a pressure");
    fails("[stations]\nS1 0 1e5 20 22\n", "the wet bulb 22 reads above the dry bulb 20");
    fails("[stations]\nS1 0 1e5 20 18 9.42\n", "a time is HH:MM, not '9.42'");
    fails("[stations]\nS1 0 1e5 20 18 25:00\n", "a time is HH:MM");
    fails("[stations]\nS1 0 1e5 20 18 09:4\n", "a time is HH:MM");
    fails("[stations]\nS1 0 1e5\nS1 5 1e5\n", "station S1 is read twice");
    fails("[base]\n09:00\n", "a base reading is a time and a pressure");
    fails("[base]\n09:00 98000\n08:00 98100\n", "line 3: base readings must run forward");
    fails("[legs]\nE1 S1\n", "needs an airway, a from station and a to station");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=2 speed=3\n", "unknown leg field 'speed'");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=x\n", "quantity 'x' is not a number");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=2 l=0\n", "length must be positive");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=2 stray\n", "expected key=value");
    fails("[survey]\nsurveyor = J\n", "unknown survey setting 'surveyor'");
    fails("[survey]\nsurveyor\n", "expected key = value");
    fails("name = x\n", "line 1: everything in a survey belongs to a section");
    fails("[stations\n", "a section header ends with ']'");
    fails("[readings]\n", "unknown section [readings]");
    fails("[survey]\nname = x\n", "the survey has no legs");
}

namespace {

/// Down the downcast and along to the face, with the base barometer falling 60 Pa over the
/// morning as a front comes in.
const char* const barometer_survey = R"([survey]
name = Beacon Hill barometer traverse
density = 1.2
[base]
09:00  98210
12:00  98150
[stations]
# name  elevation  Pa       dry   wet   time
S0      150        98210    12.0  9.0   09:00
S1     -398       104640    18.5  15.0  10:30
S2     -402       104550    21.0  18.5  11:30
S3     -405       104600
[legs]
SH  S0  S1  quantity=95
E1  S1  S2  quantity=42.5 l=450 section="rect 5x4"
E2  S2  S3  quantity=40 drop=55
)";

}  // namespace

TEST_CASE("barometer readings are corrected for the weather", "[survey]") {
    auto s = bw::read_survey(barometer_survey);
    REQUIRE(s.stations.size() == 4);
    REQUIRE(s.base.size() == 2);
    CHECK(s.station("S1")->minutes == 630.0);
    CHECK(s.station("nowhere") == nullptr);
    // At 10:30 the base had fallen 30 Pa, so the reading is put back up by 30.
    CHECK(s.corrected_pressure(*s.station("S1")) == Approx(104670.0));
    CHECK(s.corrected_pressure(*s.station("S2")) == Approx(104550.0 + 50.0));
    CHECK(s.corrected_pressure(*s.station("S0")) == Approx(98210.0));
    // A station without a time cannot be corrected.
    CHECK(s.corrected_pressure(*s.station("S3")) == 104600.0);
}

TEST_CASE("base readings beyond either end hold their value", "[survey]") {
    bw::Survey s;
    s.base = {{600, 98000}, {660, 97940}};
    bw::Station early;
    early.pressure = 100000;
    early.minutes = 540;
    CHECK(s.corrected_pressure(early) == 100000.0);
    bw::Station late = early;
    late.minutes = 720;
    CHECK(s.corrected_pressure(late) == Approx(100060.0));
}

TEST_CASE("station densities come from the hygrometer", "[survey]") {
    auto s = bw::read_survey(barometer_survey);
    const auto& s1 = *s.station("S1");
    CHECK(s.density_at(s1) == Approx(bw::air::from_psychrometer(104640, 18.5, 15.0).density));
    CHECK(s.density_at(*s.station("S3")) == 1.2);
    bw::Station dry_only;
    dry_only.pressure = 100000;
    dry_only.dry = 20;
    CHECK(s.density_at(dry_only) == Approx(bw::air::dry_density(100000, 20)));
}

TEST_CASE("a barometer leg adds the weight of the air between the stations", "[survey]") {
    auto s = bw::read_survey(barometer_survey);
    const auto& s0 = *s.station("S0");
    const auto& s1 = *s.station("S1");
    double mean = 0.5 * (s.density_at(s0) + s.density_at(s1));
    double expected = 98210.0 - 104670.0 + mean * 9.81 * 548.0;
    CHECK(s.legs[0].frictional_drop == Approx(expected));
    // The shaft takes a small but real share of the fan pressure.
    CHECK(s.legs[0].frictional_drop > 0);
    CHECK(s.legs[0].frictional_drop < 200);
    CHECK(s.density_of(s.legs[0]) == Approx(mean));
    // A gauge reading in the same sheet is taken as it stands.
    CHECK(s.legs[2].frictional_drop == 55.0);
    auto r = bw::reduce(s);
    CHECK(r[1].resistance == Approx(std::abs(s.legs[1].frictional_drop) / (42.5 * 42.5)));
}

TEST_CASE("quantities come from traverses, smoke and pitot tubes", "[survey]") {
    auto s = bw::read_survey(R"([survey]
anemometer = 0.05 1.02
observer = 0.4
[legs]
A S1 S2 drop=40 velocity=2.0 section="rect 5x4"
B S2 S3 drop=10 smoke=30/45 section="rect 4x3"
C S3 S4 drop=12 pitot=15 section="circle 4"
)");
    REQUIRE(s.legs.size() == 3);
    CHECK(s.anemometer.slope == 1.02);
    // Calibrated to 2.09 m/s, then 2 percent off for the observer, over 20 m^2.
    CHECK(s.legs[0].quantity == Approx(2.09 * 19.6 / 20.0 * 20.0));
    CHECK(s.legs[1].quantity == Approx(0.8 * 30.0 / 45.0 * 12.0));
    CHECK(s.legs[2].quantity == Approx(5.0 * std::acos(-1.0) * 4.0));
}

TEST_CASE("traverse readings need what turns them into a quantity", "[survey]") {
    auto fails = [](const std::string& text, const std::string& message) {
        INFO(text);
        CHECK_THROWS_WITH(bw::read_survey(text), ContainsSubstring(message));
    };
    fails("[legs]\nA S1 S2 drop=1 velocity=2\n", "needs a section to turn its velocity reading");
    fails("[legs]\nA S1 S2 drop=1 velocity=2 quantity=3 section=\"rect 2x2\"\n",
          "gives both quantity= and velocity=");
    fails("[legs]\nA S1 S2 drop=1 smoke=30 section=\"rect 2x2\"\n", "metres/seconds");
    fails("[legs]\nA S1 S2 drop=1 smoke=30/0 section=\"rect 2x2\"\n", "positive distance");
    fails("[survey]\nanemometer = 0.05\n", "an offset and a slope");
    fails("[survey]\nanemometer = 0.05 0\n", "slope must be positive");
    fails("[survey]\nobserver = -1\n", "negative space");
}

TEST_CASE("quantities balance at the stations legs share", "[survey]") {
    auto s = bw::read_survey(R"([legs]
IN  A  B  drop=10 quantity=50
L   B  C  drop=10 quantity=30
R   B  C  drop=10 quantity=21
BACK D  C  drop=5 quantity=-49
)");
    auto b = bw::balance(s);
    // A, where the survey starts, and D, where air only leaves, say nothing.
    REQUIRE(b.size() == 2);
    CHECK(b[0].station == "B");
    CHECK(b[0].in == 50.0);
    CHECK(b[0].out == 51.0);
    CHECK(b[0].error() == Approx(-1.0));
    CHECK(b[0].relative() == Approx(-2.0 / 101.0));
    // The negative leg leaves C towards D.
    CHECK(b[1].station == "C");
    CHECK(b[1].in == 51.0);
    CHECK(b[1].out == 49.0);
    bw::StationBalance still{"X", 0, 0};
    CHECK(still.relative() == 0.0);
}

TEST_CASE("stations and base readings can be pasted with commas", "[survey]") {
    auto s = bw::read_survey(
        "[base]\r\n09:00,98210\r\n12:00, 98150\r\n[stations]\r\n"
        "S1,-398,104640,18.5,15.0,10:30\r\nS2,-402,104550\r\n[legs]\r\n"
        "E1 S1 S2 quantity=40\r\n");
    REQUIRE(s.stations.size() == 2);
    CHECK(s.station("S1")->wet == 15.0);
    CHECK(s.station("S1")->minutes == 630.0);
    CHECK(s.base[1].pressure == 98150.0);
    CHECK(s.legs[0].frictional_drop ==
          Approx(s.barometer_drop(*s.station("S1"), *s.station("S2"))));
}
