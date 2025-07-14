#include "bratticeworks/check.hpp"

#include <algorithm>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/error.hpp"
#include "support.hpp"

using bw::Finding;
using Catch::Matchers::ContainsSubstring;
using support::edge;
using support::single_loop;

namespace {

const Finding* about(const std::vector<Finding>& all, const std::string& subject) {
    auto it = std::find_if(all.begin(), all.end(),
                           [&](const Finding& f) { return f.subject == subject; });
    return it == all.end() ? nullptr : &*it;
}

/// A main fan exhausting the mine and a booster underground that pushes air round a loop: from B
/// through the booster to C and back to A through a leaky crosscut.
bw::Network with_booster() {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto booster = n.add_fan(support::main_fan("booster"));
    auto c = n.add_junction({"C", -400, false});
    auto fb = edge("booster-drift", 3, c, 0.01);
    fb.fan = booster;
    n.add_branch(fb);
    n.add_branch(edge("leak", c, 2, 0.02));
    return n;
}

}  // namespace

TEST_CASE("a healthy network has nothing to report", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto s = bw::solve(n);
    CHECK(bw::check(n, s).empty());
}

TEST_CASE("velocities outside the limits are warned about", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(0).area = 20.0;    // 10 m/s
    n.branch(1).area = 1000.0;  // 0.2 m/s
    auto s = bw::solve(n);
    auto f = bw::check(n, s);
    REQUIRE(about(f, "downcast"));
    CHECK_THAT(about(f, "downcast")->message, ContainsSubstring("10.00 m/s, above the 6.00"));
    REQUIRE(about(f, "workings"));
    CHECK_THAT(about(f, "workings")->message, ContainsSubstring("0.20 m/s, below the 0.25"));
    bw::CheckLimits loose;
    loose.max_velocity = 12.0;
    loose.min_velocity = 0.1;
    CHECK(bw::check(n, s, loose).empty());
}

TEST_CASE("dead ends and still airways", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto d = n.add_junction({"HEADING", -410, false});
    n.add_branch(edge("blind", 2, d, 0.5));
    auto f = bw::check(n, bw::solve(n));
    REQUIRE(about(f, "HEADING"));
    CHECK(about(f, "HEADING")->level == Finding::Level::warning);
    REQUIRE(about(f, "blind"));
    CHECK(about(f, "blind")->message == "carries almost no air");
}

TEST_CASE("airways running backwards are noted", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    std::swap(n.branch(1).from, n.branch(1).to);
    // Reversing the drawing of the workings would leave the fan pulling against it, so draw a
    // second, reversed copy beside it instead.
    std::swap(n.branch(1).from, n.branch(1).to);
    n.add_branch(edge("backwards", 3, 2, 0.03));
    auto f = bw::check(n, bw::solve(n));
    REQUIRE(about(f, "backwards"));
    CHECK(about(f, "backwards")->level == Finding::Level::note);
    CHECK_THAT(about(f, "backwards")->message, ContainsSubstring("from PIT-BOTTOM to RETURN"));
}

TEST_CASE("a stalled fan and a needed booster are problems", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(1).fixed_quantity = 30.0;
    auto f = bw::check(n, bw::solve(n));
    REQUIRE(about(f, "main"));
    CHECK(about(f, "main")->level == Finding::Level::problem);
    CHECK_THAT(about(f, "main")->message, ContainsSubstring("is stalled at 30.00 m3/s"));

    auto m = single_loop(0.01, 0.03, 0.01);
    m.add_branch(edge("second", 2, 3, 0.12));
    m.branch(3).fixed_quantity = 150.0;
    auto g = bw::check(m, bw::solve(m));
    REQUIRE(about(g, "second"));
    CHECK(about(g, "second")->level == Finding::Level::problem);
    CHECK_THAT(about(g, "second")->message, ContainsSubstring("without a booster of"));
}

TEST_CASE("a fan off the end of its curve is warned about", "[check]") {
    auto n = single_loop(0.002, 0.004, 0.002);
    auto f = bw::check(n, bw::solve(n));
    REQUIRE(about(f, "main"));
    CHECK(about(f, "main")->level == Finding::Level::warning);
    CHECK_THAT(about(f, "main")->message, ContainsSubstring("beyond the points"));
}

TEST_CASE("a booster driving air round a loop underground is recirculating", "[check]") {
    auto n = with_booster();
    auto s = bw::solve(n);
    auto f = bw::check(n, s);
    auto it = std::find_if(f.begin(), f.end(), [](const Finding& x) {
        return x.message.find("recirculates") != std::string::npos;
    });
    REQUIRE(it != f.end());
    CHECK(it->level == Finding::Level::problem);
    CHECK_THAT(it->message, ContainsSubstring("fan booster recirculates air round a loop of 3"));
    // Problems are listed before anything else.
    CHECK(f.front().level == Finding::Level::problem);
}

TEST_CASE("levels have names", "[check]") {
    CHECK(std::string(bw::level_name(Finding::Level::note)) == "note");
    CHECK(std::string(bw::level_name(Finding::Level::warning)) == "warning");
    CHECK(std::string(bw::level_name(Finding::Level::problem)) == "problem");
}

TEST_CASE("a tidy network has nothing to lint", "[check]") {
    CHECK(bw::lint(single_loop(0.01, 0.03, 0.01)).empty());
}

TEST_CASE("lint finds what reads correctly but looks wrong", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.add_fan(support::main_fan("spare"));
    n.add_junction({"LOST", -500, false});
    n.add_branch(edge("short", 2, 3, 0.0));
    n.add_branch(edge("twice", 3, 2, 0.03));
    auto f = bw::lint(n);
    REQUIRE(about(f, "spare"));
    CHECK(about(f, "spare")->message == "is not installed in any airway");
    REQUIRE(about(f, "LOST"));
    CHECK(about(f, "LOST")->message == "is not reached by any airway");
    CHECK(about(f, "LOST")->level == Finding::Level::problem);
    REQUIRE(about(f, "short"));
    CHECK(about(f, "short")->level == Finding::Level::problem);
    REQUIRE(about(f, "twice"));
    CHECK(about(f, "twice")->level == Finding::Level::note);
    CHECK_THAT(about(f, "twice")->message, ContainsSubstring("same junctions as workings"));
    CHECK(f.front().level == Finding::Level::problem);
}

TEST_CASE("an airway's own velocity limits take the place of the usual ones", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.branch(0).area = 20.0;  // 10 m/s, allowed in a shaft
    n.branch(0).max_velocity = 12.0;
    n.branch(1).area = 50.0;  // 4 m/s, too fast for a belt road
    n.branch(1).max_velocity = 3.5;
    auto f = bw::check(n, bw::solve(n));
    CHECK_FALSE(about(f, "downcast"));
    REQUIRE(about(f, "workings"));
    CHECK_THAT(about(f, "workings")->message, ContainsSubstring("above the 3.50 m/s limit"));
    n.branch(1).max_velocity.reset();
    n.branch(1).min_velocity = 4.5;
    auto g = bw::check(n, bw::solve(n));
    REQUIRE(about(g, "workings"));
    CHECK_THAT(about(g, "workings")->message, ContainsSubstring("below the 4.50 m/s limit"));
}

TEST_CASE("velocity limits must leave room for the air", "[check]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto b = edge("x", 2, 3, 0.1);
    b.min_velocity = 5.0;
    b.max_velocity = 4.0;
    CHECK_THROWS_AS(n.add_branch(b), bw::InputError);
    b.min_velocity = -1.0;
    b.max_velocity.reset();
    CHECK_THROWS_AS(n.add_branch(b), bw::InputError);
}

TEST_CASE("a fan far from its best point is warned about", "[check]") {
    // A stiff mine pushes the main fan up its curve to 150 m^3/s, where it is 0.6 efficient.
    auto n = single_loop(0.02, 0.06, 0.02);
    auto s = bw::solve(n);
    CHECK_FALSE(about(bw::check(n, s), "main"));
    bw::CheckLimits fussy;
    fussy.min_efficiency = 0.9;
    auto f = bw::check(n, s, fussy);
    REQUIRE(about(f, "main"));
    CHECK(about(f, "main")->level == Finding::Level::warning);
    CHECK_THAT(about(f, "main")->message, ContainsSubstring("below the 90% expected"));
}
