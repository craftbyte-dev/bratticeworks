#include "bratticeworks/schematic.hpp"

#include <sstream>
#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "support.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::EndsWith;
using Catch::Matchers::StartsWith;

namespace {

std::string draw(const bw::Network& n, const bw::Solution* s, bw::SchematicStyle style = {}) {
    std::ostringstream out;
    bw::write_schematic(n, s, out, style);
    return out.str();
}

}  // namespace

TEST_CASE("names and labels are quoted for DOT", "[schematic]") {
    CHECK(bw::dot_quote("E5") == "\"E5\"");
    // MSVC cannot pass raw strings holding quotes and backslashes through Catch's macros, so
    // they are named first.
    const std::string awkward = R"(say "no" \ here)";
    const std::string awkward_quoted = R"("say \"no\" \\ here")";
    const std::string two_lines = R"("E5\n42.0 m3/s")";
    const std::string slash = R"(a\b)";
    const std::string slash_quoted = R"("a\\b")";
    CHECK(bw::dot_quote(awkward) == awkward_quoted);
    CHECK(bw::dot_label({"E5", "42.0 m3/s"}) == two_lines);
    CHECK(bw::dot_label({slash}) == slash_quoted);
    CHECK(bw::dot_label({}) == "\"\"");
}

TEST_CASE("a solved network is drawn the way the air goes", "[schematic]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    n.name = "Little Pit";
    n.add_branch(support::edge("back", 3, 2, 0.12));
    auto s = bw::solve(n);
    auto dot = draw(n, &s);
    INFO(dot);
    CHECK_THAT(dot, StartsWith("digraph \"Little Pit\" {\n  rankdir=LR;\n"));
    CHECK_THAT(dot, EndsWith("}\n"));
    CHECK_THAT(dot, ContainsSubstring("  \"DC\" [shape=box"));
    CHECK_THAT(dot, ContainsSubstring("  \"PIT-BOTTOM\";\n"));
    // The heaviest airway gets the widest pen.
    CHECK_THAT(dot, ContainsSubstring("\"DC\" -> \"PIT-BOTTOM\" [label=\"downcast\\n"));
    CHECK_THAT(dot, ContainsSubstring("penwidth=6.00"));
    // Drawn from RETURN to PIT-BOTTOM, the extra airway carries air the other way.
    CHECK_THAT(dot, ContainsSubstring("\"PIT-BOTTOM\" -> \"RETURN\" [label=\"back\\n"));
    CHECK_THAT(dot, ContainsSubstring("color=\"#c0392b\""));
}

TEST_CASE("an unsolved network is drawn as it was entered", "[schematic]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    n.branch(1).fixed_quantity = 100.0;
    bw::SchematicStyle down;
    down.left_to_right = false;
    auto dot = draw(n, nullptr, down);
    CHECK_THAT(dot, StartsWith("digraph \"network\" {\n  node"));
    CHECK_THAT(dot, ContainsSubstring("\"PIT-BOTTOM\" -> \"RETURN\" [label=\"workings\", "
                                      "color=\"#2e6da4\"]"));
    CHECK_THAT(dot, !ContainsSubstring("penwidth"));
    CHECK_THAT(dot, !ContainsSubstring("m3/s"));
}

TEST_CASE("still airways are dashed", "[schematic]") {
    auto n = support::single_loop(0.01, 0.03, 0.01);
    auto d = n.add_junction({"BLIND", -405, false});
    n.add_branch(support::edge("heading", 2, d, 0.4));
    auto s = bw::solve(n);
    bw::SchematicStyle bare;
    bare.quantities = false;
    auto dot = draw(n, &s, bare);
    CHECK_THAT(dot, ContainsSubstring("[label=\"heading\", penwidth=0.50, style=dashed]"));
}
