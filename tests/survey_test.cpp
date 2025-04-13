#include "bratticeworks/survey.hpp"

#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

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
    fails("[legs]\nE1 S1 S2 drop=1\n", "line 2: leg E1 needs both drop= and quantity=");
    fails("[legs]\nE1 S1\n", "needs an airway, a from station and a to station");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=2 speed=3\n", "unknown leg field 'speed'");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=x\n", "quantity 'x' is not a number");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=2 l=0\n", "length must be positive");
    fails("[legs]\nE1 S1 S2 drop=1 quantity=2 stray\n", "expected key=value");
    fails("[survey]\nobserver = J\n", "unknown survey setting 'observer'");
    fails("[survey]\nobserver\n", "expected key = value");
    fails("name = x\n", "line 1: everything in a survey belongs to a section");
    fails("[stations\n", "a section header ends with ']'");
    fails("[readings]\n", "unknown section [readings]");
    fails("[survey]\nname = x\n", "the survey has no legs");
}
