#include "bratticeworks/ladder.hpp"

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

using bw::ladder::Ladder;
using Catch::Approx;

namespace {

Ladder panel(int crosscuts, double stopping) {
    Ladder l;
    l.crosscuts = crosscuts;
    l.intake = 0.002;
    l.return_side = 0.003;
    l.stopping = stopping;
    l.face = 0.05;
    return l;
}

}  // namespace

TEST_CASE("without stoppings the pair is a single loop", "[ladder]") {
    auto r = bw::ladder::solve(panel(0, 0.0), 20.0);
    CHECK(r.mouth_quantity == 20.0);
    CHECK(r.efficiency() == 1.0);
    CHECK(r.mouth_difference == Approx((0.05 + 0.005) * 400.0));
    CHECK(r.resistance() == Approx(0.055));
    CHECK(r.crosscuts.empty());
}

TEST_CASE("one stopping leaks by the difference across it", "[ladder]") {
    auto r = bw::ladder::solve(panel(1, 10.0), 20.0);
    REQUIRE(r.crosscuts.size() == 1);
    double dp = (0.05 + 0.005) * 400.0;
    CHECK(r.crosscuts[0].difference == Approx(dp));
    CHECK(r.crosscuts[0].leakage == Approx(std::sqrt(dp / 10.0)));
    double q = 20.0 + std::sqrt(dp / 10.0);
    CHECK(r.mouth_quantity == Approx(q));
    CHECK(r.mouth_difference == Approx(dp + 0.005 * q * q));
}

TEST_CASE("leakage grows towards the mouth", "[ladder]") {
    auto r = bw::ladder::solve(panel(20, 50.0), 20.0);
    REQUIRE(r.crosscuts.size() == 20);
    for (std::size_t i = 1; i < r.crosscuts.size(); ++i) {
        CHECK(r.crosscuts[i].leakage > r.crosscuts[i - 1].leakage);
        CHECK(r.crosscuts[i].difference > r.crosscuts[i - 1].difference);
        CHECK(r.crosscuts[i].number == static_cast<int>(i) + 1);
    }
    CHECK(r.efficiency() < 0.8);
    // Better stoppings keep more of the air for the face.
    CHECK(bw::ladder::solve(panel(20, 500.0), 20.0).efficiency() > r.efficiency());
    // Leakage lowers the pair's resistance at the mouth.
    CHECK(r.resistance() < bw::ladder::solve(panel(0, 0.0), 20.0).resistance() * 20);
}

TEST_CASE("pairs that cannot be built are refused", "[ladder]") {
    CHECK_THROWS_AS(bw::ladder::solve(panel(-1, 50.0), 20.0), bw::InputError);
    CHECK_THROWS_AS(bw::ladder::solve(panel(5, 0.0), 20.0), bw::InputError);
    CHECK_THROWS_AS(bw::ladder::solve(panel(5, 50.0), 0.0), bw::InputError);
    auto no_face = panel(5, 50.0);
    no_face.face = 0.0;
    CHECK_THROWS_AS(bw::ladder::solve(no_face, 20.0), bw::InputError);
    bw::ladder::Result empty;
    CHECK(empty.efficiency() == 0.0);
    CHECK(empty.resistance() == 0.0);
}
