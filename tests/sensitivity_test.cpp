#include "bratticeworks/sensitivity.hpp"

#include <cmath>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"
#include "support.hpp"

using Catch::Approx;
using support::edge;
using support::single_loop;

TEST_CASE("in a single loop every airway weighs by its share of the resistance", "[sensitivity]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    auto all = bw::sensitivity(n, 1);
    REQUIRE(all.size() == 3);
    // The workings hold three fifths of the resistance, so they move the air most.
    CHECK(all[0].branch == 1);
    CHECK(all[0].change < 0);
    CHECK(all[0].elasticity < 0);
    // The two shafts are alike and weigh a third as much.
    CHECK(all[1].elasticity == Approx(all[2].elasticity).epsilon(1e-3));
    CHECK(all[0].elasticity == Approx(3 * all[1].elasticity).epsilon(0.02));
}

TEST_CASE("a parallel district takes air from its neighbour when it stiffens", "[sensitivity]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    n.add_branch(edge("second", 2, 3, 0.12));
    auto all = bw::sensitivity(n, 3);
    // Raising the first district's resistance pushes more air down the second.
    for (const auto& i : all) {
        if (i.branch == 1) {
            CHECK(i.change > 0);
        }
        if (i.branch == 3) {
            CHECK(i.change < 0);
        }
    }
    // The second district's own resistance matters most to it.
    CHECK(all[0].branch == 3);
}

TEST_CASE("airways without resistance are left out", "[sensitivity]") {
    auto n = single_loop(0.01, 0.03, 0.0);
    auto all = bw::sensitivity(n, 1);
    CHECK(all.size() == 2);
}

TEST_CASE("sensitivity needs a free network and a real target", "[sensitivity]") {
    auto n = single_loop(0.01, 0.03, 0.01);
    CHECK_THROWS_AS(bw::sensitivity(n, 7), bw::InputError);
    CHECK_THROWS_AS(bw::sensitivity(n, 1, 0.0), bw::InputError);
    CHECK_THROWS_AS(bw::sensitivity(n, 1, 2.0), bw::InputError);
    n.branch(1).fixed_quantity = 100.0;
    CHECK_THROWS_AS(bw::sensitivity(n, 1), bw::InputError);
}
