#include "bratticeworks/meshes.hpp"

#include <algorithm>
#include <string>

#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

using bw::Branch;
using bw::Network;
using bw::TreeRole;

namespace {

Branch edge(std::string id, std::size_t from, std::size_t to, double r) {
    Branch b;
    b.id = std::move(id);
    b.from = from;
    b.to = to;
    b.resistance = r;
    return b;
}

/// Checks that a mesh is a closed walk that starts along its chord.
bool closed(const Network& n, const bw::Mesh& m) {
    auto map = n.node_map();
    if (m.branches.empty() || m.branches.front().branch != m.chord ||
        m.branches.front().sign != 1) {
        return false;
    }
    std::size_t start = map[n.branch(m.chord).from];
    std::size_t at = start;
    for (const auto& mb : m.branches) {
        const auto& b = n.branch(mb.branch);
        std::size_t tail = map[mb.sign > 0 ? b.from : b.to];
        std::size_t head = map[mb.sign > 0 ? b.to : b.from];
        if (tail != at) {
            return false;
        }
        at = head;
    }
    return at == start;
}

/// A mine with a downcast and upcast shaft, two parallel districts and a crosscut between them.
Network mine() {
    Network n;
    auto s1 = n.add_junction({"DC", 0, true});
    auto s2 = n.add_junction({"UC", 0, true});
    auto a = n.add_junction({"A", -300, false});
    auto b = n.add_junction({"B", -300, false});
    auto c = n.add_junction({"C", -300, false});
    auto d = n.add_junction({"D", -300, false});
    n.add_branch(edge("shaft-dc", s1, a, 0.02));
    n.add_branch(edge("east-in", a, b, 0.10));
    n.add_branch(edge("west-in", a, c, 0.30));
    n.add_branch(edge("east-out", b, d, 0.12));
    n.add_branch(edge("west-out", c, d, 0.25));
    n.add_branch(edge("crosscut", b, c, 0.80));
    n.add_branch(edge("shaft-uc", d, s2, 0.03));
    return n;
}

}  // namespace

TEST_CASE("there is one mesh for each chord", "[meshes]") {
    auto n = mine();
    auto meshes = bw::fundamental_meshes(n);
    // branches - nodes + 1 with the surface as one node: 7 - 5 + 1.
    REQUIRE(meshes.size() == 3);
    for (const auto& m : meshes) {
        CHECK(closed(n, m));
    }
}

TEST_CASE("the tree takes the least resistance, leaving stiff airways as chords", "[meshes]") {
    auto n = mine();
    auto meshes = bw::fundamental_meshes(n);
    std::vector<std::string> chords;
    for (const auto& m : meshes) {
        chords.push_back(n.branch(m.chord).id);
    }
    std::sort(chords.begin(), chords.end());
    // Both shafts reach the surface node, so once east-in joins B the east return would close a
    // loop through the atmosphere; the stiffer west-in and crosscut are left out too.
    CHECK(chords == std::vector<std::string>{"crosscut", "east-out", "west-in"});
}

TEST_CASE("fans prefer to be chords and fixed quantities must be", "[meshes]") {
    auto n = mine();
    std::vector<TreeRole> roles(n.branches().size(), TreeRole::any);
    roles[*n.find_branch("shaft-uc")] = TreeRole::prefer_chord;
    roles[*n.find_branch("east-out")] = TreeRole::must_chord;
    auto meshes = bw::fundamental_meshes(n, roles);
    REQUIRE(meshes.size() == 3);
    std::vector<std::string> chords;
    for (const auto& m : meshes) {
        CHECK(closed(n, m));
        chords.push_back(n.branch(m.chord).id);
    }
    CHECK(std::count(chords.begin(), chords.end(), "shaft-uc") == 1);
    CHECK(std::count(chords.begin(), chords.end(), "east-out") == 1);
}

TEST_CASE("a fan that is the only way out enters the tree", "[meshes]") {
    Network n;
    auto s = n.add_junction({"S", 0, true});
    auto a = n.add_junction({"A", -100, false});
    auto b = n.add_junction({"B", -100, false});
    n.add_branch(edge("in", s, a, 0.1));
    n.add_branch(edge("left", a, b, 0.2));
    n.add_branch(edge("right", a, b, 0.4));
    n.add_branch(edge("fan", b, s, 0.0));
    std::vector<TreeRole> roles{TreeRole::any, TreeRole::any, TreeRole::any,
                                TreeRole::prefer_chord};
    auto meshes = bw::fundamental_meshes(n, roles);
    REQUIRE(meshes.size() == 2);
    for (const auto& m : meshes) {
        CHECK(closed(n, m));
    }
}

TEST_CASE("a fixed quantity that is the only connection cannot be set", "[meshes]") {
    Network n;
    auto s = n.add_junction({"S", 0, true});
    auto a = n.add_junction({"A", -100, false});
    n.add_branch(edge("in", s, a, 0.1));
    n.add_branch(edge("out", a, s, 0.1));
    auto b = n.add_junction({"B", -120, false});
    n.add_branch(edge("spur", a, b, 0.3));
    n.add_branch(edge("back", b, s, 0.3));
    std::vector<TreeRole> roles{TreeRole::must_chord, TreeRole::must_chord, TreeRole::any,
                                TreeRole::any};
    // Without "in" or "out" in the tree the surface is still reached through the spur.
    CHECK(bw::fundamental_meshes(n, roles).size() == 2);
    roles = {TreeRole::any, TreeRole::any, TreeRole::must_chord, TreeRole::must_chord};
    CHECK_THROWS_AS(bw::fundamental_meshes(n, roles), bw::NetworkError);
}

TEST_CASE("a network in pieces has no meshes to solve", "[meshes]") {
    auto n = mine();
    auto x = n.add_junction({"OLD-A", -200, false});
    auto y = n.add_junction({"OLD-B", -200, false});
    n.add_branch(edge("sealed", x, y, 5.0));
    try {
        bw::fundamental_meshes(n);
        FAIL("expected a network error");
    } catch (const bw::NetworkError& e) {
        CHECK(std::string(e.what()).find("OLD-A") != std::string::npos);
    }
    CHECK_THROWS_AS(bw::fundamental_meshes(n, {}), std::logic_error);
}
