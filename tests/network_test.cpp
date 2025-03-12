#include "bratticeworks/network.hpp"

#include <limits>

#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

using bw::Branch;
using bw::Junction;
using bw::Network;

namespace {

Branch edge(std::string id, std::size_t from, std::size_t to, double r) {
    Branch b;
    b.id = std::move(id);
    b.from = from;
    b.to = to;
    b.resistance = r;
    return b;
}

/// Two shafts from the surface to a pit bottom loop.
Network two_shafts() {
    Network n;
    n.name = "two shafts";
    auto dc = n.add_junction({"DC-TOP", 0, true});
    auto uc = n.add_junction({"UC-TOP", 12, true});
    auto dcb = n.add_junction({"DC-BOT", -450, false});
    auto ucb = n.add_junction({"UC-BOT", -440, false});
    auto w = n.add_junction({"W1", -460, false});
    n.add_branch(edge("1", dc, dcb, 0.05));
    n.add_branch(edge("2", dcb, w, 0.12));
    n.add_branch(edge("3", w, ucb, 0.15));
    n.add_branch(edge("4", ucb, uc, 0.06));
    return n;
}

}  // namespace

TEST_CASE("junctions and branches are found by name", "[network]") {
    auto n = two_shafts();
    CHECK(n.junctions().size() == 5);
    CHECK(n.branches().size() == 4);
    CHECK(n.find_junction("W1") == 4);
    CHECK_FALSE(n.find_junction("w1").has_value());
    CHECK(n.find_branch("3") == 2);
    CHECK_FALSE(n.find_branch("9").has_value());
    CHECK(n.branch(1).resistance == 0.12);
    CHECK(n.junction(2).elevation == -450);
}

TEST_CASE("surface junctions share one node", "[network]") {
    auto n = two_shafts();
    auto map = n.node_map();
    REQUIRE(map.size() == 5);
    CHECK(map[0] == 0);
    CHECK(map[1] == 0);
    CHECK(map[2] == 1);
    CHECK(map[3] == 2);
    CHECK(map[4] == 3);
    CHECK(n.node(1) == 0);
    CHECK(n.node_count() == 4);
    CHECK(n.surface_names() == std::vector<std::string>{"DC-TOP", "UC-TOP"});
}

TEST_CASE("a surface junction listed late still takes the shared node", "[network]") {
    Network n;
    n.add_junction({"A", -10, false});
    n.add_junction({"S1", 0, true});
    n.add_junction({"B", -20, false});
    n.add_junction({"S2", 5, true});
    CHECK(n.node_map() == std::vector<std::size_t>{0, 1, 2, 1});
    CHECK(n.node_count() == 3);
    CHECK(Network{}.node_count() == 0);
}

TEST_CASE("degrees count the branches at each junction", "[network]") {
    auto n = two_shafts();
    CHECK(n.degrees() == std::vector<int>{1, 1, 2, 2, 2});
}

TEST_CASE("connected parts of the network", "[network]") {
    auto n = two_shafts();
    CHECK(n.components().size() == 1);
    auto a = n.add_junction({"OLD1", -300, false});
    auto b = n.add_junction({"OLD2", -310, false});
    n.add_branch(edge("old", a, b, 1.0));
    auto parts = n.components();
    REQUIRE(parts.size() == 2);
    CHECK(parts[1] == std::vector<std::size_t>{4, 5});
}

TEST_CASE("bad junctions are refused", "[network]") {
    Network n;
    n.add_junction({"A", 0, false});
    CHECK_THROWS_AS(n.add_junction({"A", 5, false}), bw::InputError);
    CHECK_THROWS_AS(n.add_junction({"", 5, false}), bw::InputError);
    CHECK_THROWS_AS(n.add_junction({"B", std::numeric_limits<double>::infinity(), false}),
                    bw::InputError);
}

TEST_CASE("bad branches are refused", "[network]") {
    auto n = two_shafts();
    CHECK_THROWS_AS(n.add_branch(edge("1", 2, 4, 0.1)), bw::InputError);
    CHECK_THROWS_AS(n.add_branch(edge("", 2, 4, 0.1)), bw::InputError);
    CHECK_THROWS_AS(n.add_branch(edge("x", 2, 9, 0.1)), bw::InputError);
    CHECK_THROWS_AS(n.add_branch(edge("x", 2, 2, 0.1)), bw::InputError);
    CHECK_THROWS_AS(n.add_branch(edge("x", 0, 1, 0.1)), bw::InputError);
    CHECK_THROWS_AS(n.add_branch(edge("x", 2, 4, -0.1)), bw::InputError);
    auto no_area = edge("x", 2, 4, 0.1);
    no_area.area = 0.0;
    CHECK_THROWS_AS(n.add_branch(no_area), bw::InputError);
    auto backwards = edge("x", 2, 4, 0.1);
    backwards.fixed_quantity = -3.0;
    CHECK_THROWS_AS(n.add_branch(backwards), bw::InputError);
    // A fan branch may carry no airway resistance of its own.
    CHECK(n.add_branch(edge("x", 2, 4, 0.0)) == 4);
}
