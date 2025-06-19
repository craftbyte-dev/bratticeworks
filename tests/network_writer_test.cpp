#include "bratticeworks/network_writer.hpp"

#include <sstream>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/network_reader.hpp"
#include "bratticeworks/solver.hpp"
#include "support.hpp"

using Catch::Approx;
using Catch::Matchers::ContainsSubstring;

namespace {

std::string written(const bw::Network& n) {
    std::ostringstream out;
    bw::write_network(n, out);
    return out.str();
}

}  // namespace

TEST_CASE("a written network reads back the same", "[writer]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    n.name = "Little Pit";
    n.outside_density = 1.23;
    n.branch(0).area = 28.5;
    n.branch(0).length = 520;
    n.branch(0).density = 1.24;
    n.branch(1).fixed_quantity = 150;
    n.branch(1).note = "the \"old\" workings";
    n.fan(0).curve = n.fan(0).curve.scaled(0.9, 1.2);
    auto text = written(n);
    INFO(text);
    auto back = bw::read_network(text);
    CHECK(back.name == "Little Pit");
    CHECK(back.outside_density == 1.23);
    REQUIRE(back.junctions().size() == n.junctions().size());
    for (std::size_t j = 0; j < n.junctions().size(); ++j) {
        CHECK(back.junction(j).name == n.junction(j).name);
        CHECK(back.junction(j).elevation == n.junction(j).elevation);
        CHECK(back.junction(j).surface == n.junction(j).surface);
    }
    REQUIRE(back.branches().size() == n.branches().size());
    for (std::size_t b = 0; b < n.branches().size(); ++b) {
        CHECK(back.branch(b).resistance == n.branch(b).resistance);
        CHECK(back.branch(b).area == n.branch(b).area);
        CHECK(back.branch(b).fixed_quantity == n.branch(b).fixed_quantity);
        CHECK(back.branch(b).density == n.branch(b).density);
        CHECK(back.branch(b).fan == n.branch(b).fan);
    }
    CHECK(back.branch(0).length == 520);
    CHECK(back.branch(1).note == "the 'old' workings");
    CHECK(back.fan(0).curve.speed_ratio() == Approx(0.9));
    CHECK(back.fan(0).curve.pressure(150) == Approx(n.fan(0).curve.pressure(150)).epsilon(1e-9));
    // And it solves to the same air.
    auto s = bw::solve(n);
    auto t = bw::solve(back);
    for (std::size_t b = 0; b < n.branches().size(); ++b) {
        CHECK(t.quantity[b] == Approx(s.quantity[b]).epsilon(1e-9));
    }
}

TEST_CASE("the written file is plain to read", "[writer]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    auto text = written(n);
    CHECK_THAT(text, ContainsSubstring("[network]\ndensity = 1.2\n"));
    CHECK_THAT(text, ContainsSubstring("[junctions]\nDC 0 surface\nUC 0 surface\n"));
    CHECK_THAT(text, ContainsSubstring("[fan main]\ndegree = 3\ndensity = 1.2\n"));
    CHECK_THAT(text, ContainsSubstring("downcast DC PIT-BOTTOM r=0.01\n"));
    CHECK_THAT(text, ContainsSubstring("upcast RETURN UC r=0.01 fan=main\n"));
    CHECK_THAT(text, !ContainsSubstring("speed ="));
}
