// The commands for measurements and equipment: survey, fan and duct.

#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "cli_support.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;
using support::run;
using support::two_districts;

namespace {

const char* const fan_curve = R"(# Main fan at 740 rpm
degree = 2
40   2640  280
120  2960  440
200  2000  600
240  1040  680
)";

}  // namespace

TEST_CASE("fan fits a curve and prints it", "[cli]") {
    auto r = run({"fan", "-"}, fan_curve);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out,
               StartsWith("fitted to 4 points within 0.0 Pa; stall at 100.00 m3/s, 3000 Pa"));
    CHECK_THAT(r.out, ContainsSubstring("   40.00  2640     280.0   37.7"));
    CHECK_THAT(r.out, ContainsSubstring("  240.00  1040     680.0   36.7"));
}

TEST_CASE("fan finds the duty against a resistance", "[cli]") {
    auto r = run({"fan", "--resistance", "0.05", "-"}, fan_curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("against 0.05000 Ns2/m8 the fan runs at 200.00 m3/s and "
                                        "2000 Pa, 600.0 kW at 66.7% efficiency\n"));
    auto stiff = run({"fan", "--resistance", "0.5", "-"}, fan_curve);
    CHECK(stiff.status == 3);
    CHECK_THAT(stiff.out, ContainsSubstring("cannot meet 0.50000"));
}

TEST_CASE("fan scales the curve by the fan laws", "[cli]") {
    auto r = run({"fan", "--speed", "0.9", "--resistance", "0.05", "-"}, fan_curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("scaled to 0.900 of the rated speed at 1.200 kg/m3"));
    CHECK_THAT(r.out, ContainsSubstring("runs at 180.00 m3/s"));
    auto thin = run({"fan", "--density", "1.0", "-"}, fan_curve);
    CHECK_THAT(thin.out, ContainsSubstring("stall at 100.00 m3/s, 2500 Pa"));
}

TEST_CASE("fan refuses what it cannot use", "[cli]") {
    CHECK(run({"fan", "--speed", "0", "-"}, fan_curve).status == 2);
    CHECK(run({"fan", "--resistance", "-1", "-"}, fan_curve).status == 2);
    auto empty = run({"fan", "-"}, "# nothing\n");
    CHECK(empty.status == 1);
    CHECK_THAT(empty.err, ContainsSubstring("no points"));
    auto bad = run({"fan", "-"}, "degree = 2\n40 x\n");
    CHECK(bad.err == "bratticeworks fan: line 2: pressure 'x' is not a number\n");
}

namespace {

const char* const survey_sheet = R"([survey]
name = East side
date = 2025-04-12
[legs]
E1 S1 S2 drop=25 quantity=42.5 l=450 section="rect 5x4"
E2 S2 S3 drop=60 quantity=24
E3 S2 S3 drop=60 quantity=18.0
)";

}  // namespace

TEST_CASE("survey reduces the legs and checks the balance", "[cli]") {
    auto r = run({"survey", "-"}, survey_sheet);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("East side, 2025-04-12\n\n"));
    CHECK_THAT(r.out, ContainsSubstring("  E1      S1    S2  42.50  25.0  1.200  0.01384  0.01384  "
                                        "0.0137  2.12"));
    CHECK_THAT(r.out, ContainsSubstring("\nbalance at stations\n"));
    CHECK_THAT(r.out, ContainsSubstring("  S2       42.50  42.00   0.50  1.2"));
}

TEST_CASE("survey flags a station out of balance", "[cli]") {
    std::string text = survey_sheet;
    text.replace(text.find("quantity=18.0"), 13, "quantity=12.0");
    text += "E4 S3 S4 drop=20 quantity=36\n";
    auto r = run({"survey", "-"}, text);
    CHECK(r.status == 3);
    CHECK_THAT(r.out, ContainsSubstring("check the quantities"));
    CHECK(run({"survey", "--tolerance", "20", "-"}, text).status == 0);
    CHECK(run({"survey", "--tolerance", "0", "-"}, text).status == 2);
}

TEST_CASE("survey writes airway lines for a network file", "[cli]") {
    auto r = run({"survey", "--airways", "-"}, survey_sheet);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("E1 S1 S2 r=0.013841 section=\"area 20.000 per 18.000\"\n"));
    CHECK_THAT(r.out, ContainsSubstring("E2 S2 S3 r=0.104167\n"));
}

TEST_CASE("duct finds the fan duty for the face", "[cli]") {
    auto r = run({"duct", "--length", "500", "--diameter", "0.9", "--face", "5", "--leakage",
                  "0.05", "--every", "100"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("500 m of 0.90 m duct: the fan passes "));
    CHECK_THAT(r.out, ContainsSubstring("5.00 m3/s reaches the face"));
    CHECK_THAT(r.out, ContainsSubstring("\n         100  5.10  450\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n         500  5.00   37\n"));
}

TEST_CASE("duct runs a fan curve down the duct", "[cli]") {
    const char* curve = "degree = 2\n2 2920\n4 2680\n6 2280\n8 1720\n10 1000\n";
    auto r = run({"duct", "--length", "500", "--diameter", "0.9", "--fan", "-"}, curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("100.0% of it"));
    CHECK(run({"duct", "--length", "500", "--diameter", "0.9"}).status == 2);
    CHECK(run({"duct", "--length", "500", "--diameter", "0.9", "--face", "5", "--fan", "-"}, curve)
              .status == 2);
    CHECK(run({"duct", "--length", "500", "--diameter", "0.9", "--face", "5", "--every", "0"})
              .status == 2);
    CHECK(run({"duct", "--length", "500", "--diameter", "0", "--face", "5"}).status == 1);
}

TEST_CASE("fan combines two curves", "[cli]") {
    auto r = run({"fan", "--parallel", "-", "--resistance", "0.01", "-"}, fan_curve);
    INFO(r.out + r.err);
    // Standard input can only be read once, so the second curve must come from a file.
    CHECK(r.status == 1);
    CHECK(run({"fan", "--series", "a", "--parallel", "b", "-"}, fan_curve).status == 2);
}

TEST_CASE("fan finds the speed for a duty", "[cli]") {
    auto r = run({"fan", "--duty", "180:1620", "-"}, fan_curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out,
               ContainsSubstring("180.00 m3/s at 1620 Pa needs 0.900 of this curve's speed"));
    auto stalled = run({"fan", "--duty", "20:3000", "-"}, fan_curve);
    CHECK(stalled.status == 3);
    CHECK_THAT(stalled.out, ContainsSubstring("no speed of this fan passes"));
    CHECK(run({"fan", "--duty", "180", "-"}, fan_curve).status == 2);
    CHECK(run({"fan", "--duty", "a:b", "-"}, fan_curve).status == 2);
}

namespace {

/// The number a JSON document gives for a key, wherever it is.
double json_number(const std::string& doc, const std::string& key) {
    auto at = doc.find("\"" + key + "\": ");
    REQUIRE(at != std::string::npos);
    return std::stod(doc.substr(at + key.size() + 4));
}

}  // namespace

TEST_CASE("fan writes JSON", "[cli]") {
    auto r = run({"fan", "--json", "--resistance", "0.05", "--duty", "180:1620", "-"}, fan_curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("\n  \"points\": 4,"));
    CHECK_THAT(r.out, ContainsSubstring("\"stall_quantity\": "));
    CHECK(json_number(r.out, "operating_quantity") == Catch::Approx(200.0).epsilon(1e-9));
    CHECK(json_number(r.out, "speed_for_duty") == Catch::Approx(0.9).epsilon(1e-9));
    CHECK(run({"fan", "--csv", "-"}, fan_curve).status == 2);
}

TEST_CASE("calibrate reads one of its files at most from standard input", "[cli]") {
    auto r = run({"calibrate", "-", "-"}, two_districts);
    CHECK(r.status == 2);
    CHECK_THAT(r.err, ContainsSubstring("only one of the network and the survey"));
    CHECK(run({"calibrate", "-"}, two_districts).status == 2);
}

TEST_CASE("survey writes JSON", "[cli]") {
    auto r = run({"survey", "--json", "-"}, survey_sheet);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out,
               ContainsSubstring("\n  \"name\": \"East side\",\n  \"date\": \"2025-04-12\","));
    CHECK_THAT(r.out, ContainsSubstring("\"airway\": \"E1\""));
    CHECK_THAT(r.out, ContainsSubstring("\"friction_factor\": null"));
    CHECK_THAT(r.out, ContainsSubstring("\"station\": \"S2\""));
    CHECK(run({"survey", "--csv", "--json", "-"}, survey_sheet).status == 2);
}

TEST_CASE("survey writes its legs as comma separated values", "[cli]") {
    auto r = run({"survey", "--csv", "-"}, survey_sheet);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("airway,from,to,m3/s,Pa,kg/m3,Ns2/m8,at 1.2,k,m/s\n"));
    CHECK_THAT(r.out,
               ContainsSubstring("\nE1,S1,S2,42.50,25.0,1.200,0.01384,0.01384,0.0137,2.12\n"));
    CHECK_THAT(r.out, !ContainsSubstring("East side"));
    CHECK_THAT(r.out, !ContainsSubstring("balance"));
    CHECK(run({"survey", "--csv", "--airways", "-"}, survey_sheet).status == 2);
}
