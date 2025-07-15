// The worked examples in examples/ read, solve and reduce as their comments say they do.

#include <cmath>
#include <filesystem>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/check.hpp"
#include "bratticeworks/duct.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/network_reader.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/scenario.hpp"
#include "bratticeworks/solver.hpp"
#include "bratticeworks/survey.hpp"
#include "bratticeworks/text.hpp"
#include "bratticeworks/units.hpp"
#include "cli_support.hpp"

using Catch::Approx;
using Catch::Matchers::ContainsSubstring;

namespace {

const std::filesystem::path examples = BRATTICEWORKS_EXAMPLES;

std::string path(const std::string& relative) {
    return (examples / relative).string();
}

}  // namespace

TEST_CASE("Beacon Hill solves with its main fan on the stable side", "[examples]") {
    auto n = bw::read_network_file(path("beacon-hill/beacon-hill.ini"));
    CHECK(n.name == "Beacon Hill colliery");
    auto s = bw::solve(n);
    auto duty = bw::fan_duties(n, s).at(0);
    CHECK_FALSE(duty.stalled);
    CHECK_FALSE(duty.off_curve);
    CHECK(duty.quantity > 200.0);
    CHECK(duty.quantity < 260.0);
    CHECK(*duty.efficiency > 0.7);
    // The longwall gets its 65 m^3/s through a regulator, not a booster.
    auto face = *n.find_branch("FACE");
    CHECK(s.quantity[face] == Approx(65.0));
    CHECK(s.regulator_pressure[face] > 0);
    // Cold air in the downcast and warm air in the upcast help the fan.
    CHECK(bw::natural_ventilation(n, s.meshes.front()) > 0);
    // The shafts carry their own limit, so the usual limits find nothing.
    CHECK(bw::check(n, s).empty());
}

TEST_CASE("the Beacon Hill survey closes at every station", "[examples]") {
    auto survey = bw::read_survey(bw::text::read_file(path("beacon-hill/march-2025-survey.ini")));
    for (const auto& b : bw::balance(survey)) {
        INFO(b.station);
        CHECK(std::abs(b.relative()) < 0.01);
    }
    // The surveyed face matches the longwall's friction factor.
    auto reduced = bw::reduce(survey);
    for (const auto& r : reduced) {
        if (survey.legs[r.leg].airway == "FACE") {
            CHECK(*r.friction_factor == Approx(0.040).epsilon(0.02));
        }
    }
}

TEST_CASE("the Beacon Hill scenarios read and run", "[examples]") {
    auto n = bw::read_network_file(path("beacon-hill/beacon-hill.ini"));
    auto base = bw::solve(n);
    auto frozen = bw::scenario::freeze(n, base);
    for (const char* file :
         {"main-fan-stops.txt", "airlock-open.txt", "new-stoppings.txt", "reverse-main-fan.txt"}) {
        INFO(file);
        std::vector<bw::scenario::Change> changes;
        const std::string body =
            bw::text::read_file(path(std::string("beacon-hill/scenarios/") + file));
        for (const auto& [number, raw] : bw::text::lines(body)) {
            auto line = bw::text::strip_comment(raw);
            if (!line.empty()) {
                changes.push_back(bw::scenario::parse(line));
            }
        }
        REQUIRE_FALSE(changes.empty());
        auto after = bw::solve(bw::scenario::apply(frozen, changes));
        CHECK(after.quantity.size() == base.quantity.size());
    }
}

TEST_CASE("Kestrel reads in imperial units and solves", "[examples]") {
    auto n = bw::read_network_file(path("kestrel/kestrel.ini"));
    auto s = bw::solve(n);
    auto duty = bw::fan_duties(n, s).at(0);
    CHECK_FALSE(duty.stalled);
    double kcfm = bw::units::cubic_feet_per_minute(duty.quantity) / 1000.0;
    CHECK(kcfm > 200.0);
    CHECK(kcfm < 260.0);
    auto l650 = *n.find_branch("L650");
    CHECK(bw::units::cubic_feet_per_minute(s.quantity[l650]) == Approx(60000.0));
}

TEST_CASE("the Kestrel auxiliary fan drives a development duct", "[examples]") {
    auto fan = bw::read_fan_curve(bw::text::read_file(path("kestrel/curves/aux-fan.txt")));
    bw::duct::Duct d;
    d.length = 400;
    d.diameter = 0.9;
    d.leakage = 0.05;
    auto duty = bw::duct::with_fan(d, fan);
    CHECK(duty.face_quantity > 5.0);
    CHECK(duty.efficiency() > 0.9);
}

TEST_CASE("every example runs through the command line", "[examples]") {
    auto solve = support::run({"solve", path("beacon-hill/beacon-hill.ini")});
    CHECK(solve.status == 0);
    CHECK_THAT(solve.out, ContainsSubstring("Beacon Hill colliery: 21 airways"));
    auto imperial = support::run({"solve", "--imperial", path("kestrel/kestrel.ini")});
    CHECK(imperial.status == 0);
    auto survey = support::run({"survey", path("beacon-hill/march-2025-survey.ini")});
    CHECK(survey.status == 0);
    auto stop =
        support::run({"scenario", "--changes", path("beacon-hill/scenarios/main-fan-stops.txt"),
                      path("beacon-hill/beacon-hill.ini")});
    CHECK(stop.status == 0);
    CHECK_THAT(stop.out, ContainsSubstring("stopped"));
}

TEST_CASE("the Beacon Hill survey calibrates the network", "[examples]") {
    auto r = support::run({"calibrate", path("beacon-hill/beacon-hill.ini"),
                           path("beacon-hill/march-2025-survey.ini")});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, Catch::Matchers::StartsWith("8 of 8 survey legs matched an airway"));
    CHECK_THAT(r.out, ContainsSubstring("  FACE           0.04321   0.04325   1.00\n"));
    CHECK_THAT(r.out, ContainsSubstring("\ncalibrated model against the survey\n"));
    CHECK_THAT(r.out, ContainsSubstring("  FACE         64.97  65.00    0.0\n"));
}

TEST_CASE("a calibrated network is written out and reads back", "[examples]") {
    auto out = std::filesystem::temp_directory_path() / "bratticeworks-calibrated.ini";
    auto r =
        support::run({"calibrate", "--write", out.string(), path("beacon-hill/beacon-hill.ini"),
                      path("beacon-hill/march-2025-survey.ini")});
    REQUIRE(r.status == 0);
    auto n = bw::read_network_file(out);
    auto face = *n.find_branch("FACE");
    CHECK(n.branch(face).resistance == Approx(0.04325).epsilon(1e-3));
    CHECK(n.branch(face).fixed_quantity == 65.0);
    std::filesystem::remove(out);
    auto nowhere = support::run({"calibrate", "--write", "no/such/dir/x.ini",
                                 path("beacon-hill/beacon-hill.ini"),
                                 path("beacon-hill/march-2025-survey.ini")});
    CHECK(nowhere.status == 1);
}

TEST_CASE("the Beacon Hill reversal writes a full comparison", "[examples]") {
    auto r = support::run({"scenario", "--csv", "--changes",
                           path("beacon-hill/scenarios/reverse-main-fan.txt"),
                           path("beacon-hill/beacon-hill.ini")});
    REQUIRE(r.status == 0);
    // A header and one row for each of the 21 airways, every one of them reversed.
    auto lines = bw::text::lines(r.out);
    CHECK(lines.size() == 22);
    for (std::size_t i = 1; i < lines.size(); ++i) {
        CHECK(lines[i].text.ends_with(",reversed"));
    }
}
