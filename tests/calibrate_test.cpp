#include "bratticeworks/calibrate.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "support.hpp"

using Catch::Approx;

namespace {

bw::SurveyLeg leg(std::string airway, std::string from, std::string to, double drop, double q) {
    bw::SurveyLeg l;
    l.airway = std::move(airway);
    l.from = std::move(from);
    l.to = std::move(to);
    l.frictional_drop = drop;
    l.quantity = q;
    return l;
}

}  // namespace

TEST_CASE("surveyed resistances replace the model's", "[calibrate]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    bw::Survey s;
    s.legs.push_back(leg("workings", "PIT-BOTTOM", "RETURN", 900.0, 150.0));
    // Measured from the far end, against the way the airway was drawn.
    s.legs.push_back(leg("downcast", "PIT-BOTTOM", "DC", 300.0, -150.0));
    auto c = bw::calibrate(n, s);
    REQUIRE(c.changed.size() == 2);
    CHECK(c.unmatched.empty());
    CHECK(c.changed[0].before == 0.03);
    CHECK(c.changed[0].after == Approx(0.04));
    CHECK(c.changed[0].ratio() == Approx(4.0 / 3.0));
    CHECK(c.network.branch(1).resistance == Approx(0.04));
    CHECK(c.network.branch(0).resistance == Approx(300.0 / 22500.0));
    // The network it came from is left alone.
    CHECK(n.branch(1).resistance == 0.03);
}

TEST_CASE("a survey in thinner air is brought to the airway's own density", "[calibrate]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    n.branch(1).density = 1.1;
    bw::Survey s;
    s.density = 1.0;
    s.legs.push_back(leg("workings", "PIT-BOTTOM", "RETURN", 900.0, 150.0));
    auto c = bw::calibrate(n, s);
    CHECK(c.network.branch(1).resistance == Approx(0.04 * 1.2 / 1.0 * 1.1 / 1.2));
}

TEST_CASE("legs that match no airway are set aside", "[calibrate]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    bw::Survey s;
    s.legs.push_back(leg("north", "PIT-BOTTOM", "RETURN", 100.0, 50.0));
    // The right id between the wrong junctions.
    s.legs.push_back(leg("workings", "DC", "RETURN", 100.0, 50.0));
    // A gauge across the fan reads the fan, not the drift.
    s.legs.push_back(leg("upcast", "RETURN", "UC", 400.0, 150.0));
    auto c = bw::calibrate(n, s);
    CHECK(c.changed.empty());
    CHECK(c.unmatched == std::vector<std::size_t>{0, 1, 2});
    bw::Recalibrated none;
    CHECK(none.ratio() == 0.0);
}
