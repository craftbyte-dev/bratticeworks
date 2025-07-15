// The commands that solve a network: solve, check, scenario and schematic.

#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "cli_support.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;
using support::run;
using support::two_districts;

TEST_CASE("solve prints the airways, fans and fixed quantities", "[cli]") {
    auto r = run({"solve", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("Holme Moss: 4 airways, 4 junctions, 1 fan; settled in"));
    CHECK_THAT(r.out, ContainsSubstring("  east    PB      RET      60.00"));
    CHECK_THAT(r.out, ContainsSubstring("longwall"));
    CHECK_THAT(r.out, ContainsSubstring("fan main"));
    CHECK_THAT(r.out, ContainsSubstring("\nfans\n"));
    CHECK_THAT(r.out, ContainsSubstring("\nfixed quantities\n"));
    CHECK_THAT(r.out, ContainsSubstring("regulator"));
    CHECK_THAT(r.out, !ContainsSubstring("\njunctions\n"));
}

TEST_CASE("solve prints junction pressures when asked", "[cli]") {
    auto r = run({"solve", "--junctions", "-"}, two_districts);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("\njunctions\n"));
    CHECK_THAT(r.out, ContainsSubstring("DC-TOP            0.0      0.0  surface"));
}

TEST_CASE("a fixed quantity the split cannot pass asks for a booster", "[cli]") {
    std::string text = two_districts;
    text.replace(text.find("fixed=60"), 8, "fixed=150");
    auto r = run({"solve", "-"}, text);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("booster needed"));
}

TEST_CASE("solve prints natural ventilation where the shafts differ", "[cli]") {
    auto plain = run({"solve", "-"}, two_districts);
    CHECK_THAT(plain.out, !ContainsSubstring("natural ventilation"));
    std::string text = two_districts;
    text.replace(text.find("r=0.01 fan=main"), 15, "r=0.01 fan=main density=1.1");
    auto r = run({"solve", "-"}, text);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("\nnatural ventilation\n"));
}

TEST_CASE("solve writes JSON", "[cli]") {
    auto r = run({"solve", "--json", "-"}, two_districts);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("\n  \"network\": \"Holme Moss\",\n  \"iterations\": "));
    CHECK_THAT(r.out, ContainsSubstring("\"id\": \"east\""));
    CHECK_THAT(r.out, ContainsSubstring("\"fixed\": 60,"));
    CHECK_THAT(r.out, ContainsSubstring("\"fan\": \"main\""));
    CHECK_THAT(r.out, ContainsSubstring("\"stalled\": false"));
    CHECK_THAT(r.out, ContainsSubstring("\"surface\": true"));
    CHECK_THAT(r.out, ContainsSubstring("\"natural_ventilation\": ["));
    CHECK_THAT(r.out, ContainsSubstring("\"velocity\": null"));
}

TEST_CASE("solve writes comma separated tables", "[cli]") {
    auto airways = run({"solve", "--csv", "-"}, two_districts);
    REQUIRE(airways.status == 0);
    CHECK_THAT(airways.out, StartsWith("airway,from,to,m3/s,m/s,Pa,Ns2/m8,note\n"));
    CHECK_THAT(airways.out, ContainsSubstring("\neast,PB,RET,60.00,-,432.0,0.12000,longwall\n"));
    auto junctions = run({"solve", "--csv", "--junctions", "-"}, two_districts);
    CHECK_THAT(junctions.out, StartsWith("junction,elevation m,Pa,note\nDC-TOP,0.0,0.0,surface\n"));
    CHECK(run({"solve", "--csv", "--json", "-"}, two_districts).status == 2);
}

TEST_CASE("check reports and exits with 3 when there is something to look at", "[cli]") {
    auto fine = run({"check", "-"}, two_districts);
    CHECK(fine.status == 3);
    CHECK_THAT(fine.out, ContainsSubstring("warning: west air moves at 7.79 m/s, above the 6.00"));
    auto loose = run({"check", "--max-velocity", "8", "-"}, two_districts);
    CHECK(loose.status == 0);
    CHECK(loose.out == "nothing to report\n");
    CHECK(run({"check", "--max-velocity", "0.1", "-"}, two_districts).status == 2);
    CHECK(run({"check", "--min-velocity", "-1", "-"}, two_districts).status == 2);
}

TEST_CASE("solve gives the opening of a regulator in an airway of known section", "[cli]") {
    std::string text = two_districts;
    text.replace(text.find("fixed=60"), 8, "fixed=60 section=\"rect 5x4\"");
    auto r = run({"solve", "-"}, text);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("opening m2"));
    CHECK_THAT(r.out, ContainsSubstring("  east    60.00  296.1  0.08224        3.66  regulator"));
}

TEST_CASE("scenario shows where the air goes when a regulator is knocked out", "[cli]") {
    auto r = run({"scenario", "--change", "resistance east 0.12", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("Holme Moss after 1 change, with the regulators left as set\n"));
    CHECK_THAT(r.out, ContainsSubstring("  east     60.00"));
    CHECK_THAT(r.out, ContainsSubstring("\nfans\n"));
    CHECK_THAT(r.out, ContainsSubstring("that changed by less than 5%"));
    auto all = run({"scenario", "--all", "--change", "resistance east 0.12", "-"}, two_districts);
    CHECK_THAT(all.out, ContainsSubstring("  down "));
    CHECK_THAT(all.out, !ContainsSubstring("changed by less than"));
}

TEST_CASE("scenario reports a stopped fan as a problem", "[cli]") {
    auto r =
        run({"scenario", "--change", "stop main", "--change", "scale west 2", "-"}, two_districts);
    INFO(r.out);
    CHECK(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("after 2 changes"));
    CHECK_THAT(r.out, ContainsSubstring("stopped"));
    CHECK_THAT(r.out, ContainsSubstring("\nafterwards\n"));
    CHECK_THAT(r.out, ContainsSubstring("carries almost no air"));
}

TEST_CASE("scenario needs changes it can make", "[cli]") {
    CHECK(run({"scenario", "-"}, two_districts).status == 2);
    auto bad = run({"scenario", "--change", "blast east", "-"}, two_districts);
    CHECK(bad.status == 1);
    CHECK_THAT(bad.err, ContainsSubstring("unknown change 'blast'"));
    auto missing = run({"scenario", "--change", "stop booster", "-"}, two_districts);
    CHECK(missing.status == 1);
    auto file = run({"scenario", "--changes", "no/such/changes.txt", "-"}, two_districts);
    CHECK(file.status == 1);
    CHECK(run({"scenario", "--threshold", "-1", "--change", "stop main", "-"}, two_districts)
              .status == 2);
}

TEST_CASE("schematic writes a DOT graph", "[cli]") {
    auto r = run({"schematic", "-"}, two_districts);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("digraph \"Holme Moss\" {\n"));
    CHECK_THAT(r.out, ContainsSubstring("penwidth"));
    auto plain = run({"schematic", "--unsolved", "--down", "-"}, two_districts);
    CHECK_THAT(plain.out, !ContainsSubstring("penwidth"));
    CHECK_THAT(plain.out, !ContainsSubstring("rankdir"));
    auto nowhere = run({"schematic", "--out", "no/such/dir/mine.dot", "-"}, two_districts);
    CHECK(nowhere.status == 1);
    CHECK_THAT(nowhere.err, ContainsSubstring("cannot write no/such/dir/mine.dot"));
}

TEST_CASE("solve prints in imperial units when asked", "[cli]") {
    auto r = run({"solve", "--imperial", "--junctions", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("kcfm"));
    CHECK_THAT(r.out, ContainsSubstring("in.wg"));
    CHECK_THAT(r.out, ContainsSubstring("P.U."));
    CHECK_THAT(r.out, ContainsSubstring("air hp"));
    CHECK_THAT(r.out, ContainsSubstring("elevation ft"));
    // 60 m^3/s is 127.1 thousand cfm.
    CHECK_THAT(r.out, ContainsSubstring("  east    PB      RET     127.1"));
    CHECK(run({"solve", "--imperial", "--json", "-"}, two_districts).status == 2);
}

TEST_CASE("sensitivity ranks the airways that move the target", "[cli]") {
    auto r = run({"sensitivity", "--target", "west", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("west carries 155.79 m3/s; a 1% rise"));
    CHECK_THAT(r.out, ContainsSubstring("\n  west "));
    auto top = run({"sensitivity", "--target", "west", "--top", "1", "-"}, two_districts);
    CHECK_THAT(top.out, !ContainsSubstring("\n  down "));
    CHECK(run({"sensitivity", "-"}, two_districts).status == 2);
    CHECK(run({"sensitivity", "--target", "west", "--top", "0", "-"}, two_districts).status == 2);
    auto missing = run({"sensitivity", "--target", "north", "-"}, two_districts);
    CHECK(missing.status == 1);
    CHECK_THAT(missing.err, ContainsSubstring("no airway 'north'"));
}

TEST_CASE("solve can use Newton's method", "[cli]") {
    auto hc = run({"solve", "-"}, two_districts);
    auto nr = run({"solve", "--newton", "-"}, two_districts);
    REQUIRE(nr.status == 0);
    // The same tables, reached in a different number of passes.
    CHECK(hc.out.substr(hc.out.find("\n\n")) == nr.out.substr(nr.out.find("\n\n")));
}

TEST_CASE("check lints the network before solving it", "[cli]") {
    std::string text = two_districts;
    text += "short PB RET r=0\n";
    auto r = run({"check", "--max-velocity", "8", "-"}, text);
    CHECK(r.status == 3);
    CHECK_THAT(r.out, StartsWith("problem: short has no resistance and no fan"));
    // With a problem like that the network is not solved, so nothing about velocities follows.
    CHECK_THAT(r.out, !ContainsSubstring("m/s"));
    std::string spare = two_districts;
    spare += "[fan spare]\ndegree = 1\n50 1000\n100 500\n";
    auto s = run({"check", "--max-velocity", "8", "-"}, spare);
    CHECK(s.status == 3);
    CHECK(s.out == "warning: spare is not installed in any airway\n");
}

TEST_CASE("scenario writes JSON", "[cli]") {
    auto r = run({"scenario", "--json", "--change", "stop main", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("\n  \"network\": \"Holme Moss\",\n  \"airways\": ["));
    CHECK_THAT(r.out, ContainsSubstring("\"id\": \"west\""));
    CHECK_THAT(r.out, ContainsSubstring("\"after\": null"));
    CHECK_THAT(r.out, ContainsSubstring("\"level\": \"warning\""));
    CHECK(
        run({"scenario", "--csv", "--json", "--change", "stop main", "-"}, two_districts).status ==
        2);
}

TEST_CASE("scenario shows every airway reversed when the main fan is", "[cli]") {
    auto r = run({"scenario", "--change", "reverse main", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("  down    215.79"));
    CHECK_THAT(r.out, ContainsSubstring("reversed"));
}

TEST_CASE("summary sums up the network", "[cli]") {
    auto r = run({"summary", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out,
               StartsWith("Holme Moss\n  airways                       4, 0 m long where known\n"));
    CHECK_THAT(r.out, ContainsSubstring("  intake from the surface       215.79 m3/s\n"));
    CHECK_THAT(r.out, ContainsSubstring("at 1 regulator\n"));
    CHECK_THAT(r.out, ContainsSubstring("  equivalent orifice            "));
}

TEST_CASE("solve prints the meshes it worked round", "[cli]") {
    auto r = run({"solve", "--meshes", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("\nmeshes\n"));
    CHECK_THAT(r.out, ContainsSubstring("closed by east (fixed), out by 0.000 Pa\n"));
    CHECK_THAT(r.out, ContainsSubstring("closed by up, out by 0.000 Pa\n"));
    CHECK_THAT(r.out, ContainsSubstring("+east -west"));
}

TEST_CASE("check writes its findings as JSON", "[cli]") {
    auto r = run({"check", "--json", "-"}, two_districts);
    CHECK(r.status == 3);
    CHECK_THAT(r.out, ContainsSubstring("\n  \"network\": \"Holme Moss\",\n  \"findings\": ["));
    CHECK_THAT(r.out, ContainsSubstring("\"subject\": \"west\""));
    auto clean = run({"check", "--json", "--max-velocity", "8", "-"}, two_districts);
    CHECK(clean.status == 0);
    CHECK_THAT(clean.out, ContainsSubstring("\"findings\": []"));
    CHECK(run({"check", "--csv", "-"}, two_districts).status == 2);
}

TEST_CASE("check takes an efficiency limit", "[cli]") {
    auto r = run({"check", "--max-velocity", "8", "--min-efficiency", "60", "-"}, two_districts);
    CHECK(r.status == 3);
    CHECK_THAT(r.out, ContainsSubstring("warning: main runs at 57% efficiency, below the 60%"));
    CHECK(run({"check", "--min-efficiency", "100", "-"}, two_districts).status == 2);
}

TEST_CASE("scenario writes every airway as comma separated values", "[cli]") {
    auto r = run({"scenario", "--csv", "--change", "resistance east 0.12", "-"}, two_districts);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("airway,before,after,change,%,note\n"));
    // Even the airways that hardly moved are there.
    for (const char* id : {"\ndown,", "\nwest,", "\neast,", "\nup,"}) {
        CHECK_THAT(r.out, ContainsSubstring(id));
    }
    CHECK_THAT(r.out, !ContainsSubstring("regulators left as set"));
}
