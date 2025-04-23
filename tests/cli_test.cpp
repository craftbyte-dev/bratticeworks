// The program as a whole: usage, help, versions, exit statuses and the solve command.

#include <string>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "cli_support.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;
using support::run;
using support::two_districts;

TEST_CASE("no command prints the usage and fails", "[cli]") {
    auto r = run({});
    CHECK(r.status == 2);
    CHECK_THAT(r.err, StartsWith("usage: bratticeworks COMMAND"));
    CHECK(r.out.empty());
}

TEST_CASE("help and version go to standard output", "[cli]") {
    auto help = run({"help"});
    CHECK(help.status == 0);
    CHECK_THAT(help.out, ContainsSubstring("solve"));
    auto version = run({"--version"});
    CHECK(version.status == 0);
    CHECK_THAT(version.out, StartsWith("bratticeworks 0."));
    CHECK(run({"--help"}).status == 0);
}

TEST_CASE("an unknown command is named", "[cli]") {
    auto r = run({"slove"});
    CHECK(r.status == 2);
    CHECK_THAT(r.err, StartsWith("bratticeworks: unknown command 'slove'"));
    auto h = run({"help", "slove"});
    CHECK(h.status == 2);
    CHECK_THAT(h.err, StartsWith("bratticeworks: no help for 'slove'"));
}

TEST_CASE("every command explains itself", "[cli]") {
    auto r = run({"solve", "--help"});
    CHECK(r.status == 0);
    CHECK_THAT(r.out, StartsWith("usage: bratticeworks solve [--junctions] [--json | --csv] "
                                 "NETWORK"));
    CHECK(run({"help", "solve"}).out == r.out);
}

TEST_CASE("problems in the network file exit with status 1", "[cli]") {
    auto r = run({"solve", "-"}, "[junctions]\nA 0 surface\nB -10\n[airways]\n1 A C r=1\n");
    CHECK(r.status == 1);
    CHECK(r.err == "bratticeworks solve: line 5: unknown junction 'C'\n");
    auto missing = run({"solve", "no/such/mine.ini"});
    CHECK(missing.status == 1);
    CHECK_THAT(missing.err, ContainsSubstring("cannot open no/such/mine.ini"));
}

TEST_CASE("a network that cannot be solved exits with status 1", "[cli]") {
    auto r = run({"solve", "-"},
                 "[junctions]\nA 0 surface\nB -10\nC -20\nD -30\n[airways]\n1 A B r=1\n"
                 "2 B A r=1\n3 C D r=1\n");
    CHECK(r.status == 1);
    CHECK_THAT(r.err, ContainsSubstring("not connected to the rest"));
}

TEST_CASE("usage problems show the command's usage", "[cli]") {
    auto r = run({"solve"});
    CHECK(r.status == 2);
    CHECK(r.err ==
          "bratticeworks solve: expected a file\nusage: bratticeworks solve [--junctions] "
          "[--json | --csv] NETWORK\n");
    CHECK(run({"solve", "--colour", "-"}).status == 2);
}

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
    CHECK_THAT(r.out, StartsWith("{\n  \"network\": \"Holme Moss\",\n  \"iterations\": "));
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

namespace {

const char* const fan_curve = R"(# Main fan at 740 rpm
degree = 2
40   2640  280
120  2960  440
200  2000  600
240  1040  680
)";

}  // namespace

TEST_CASE("fan fits a curve and prints it", "[cli]") {
    auto r = run({"fan", "-"}, fan_curve);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out,
               StartsWith("fitted to 4 points within 0.0 Pa; stall at 100.00 m3/s, 3000 Pa"));
    CHECK_THAT(r.out, ContainsSubstring("   40.00  2640     280.0   37.7"));
    CHECK_THAT(r.out, ContainsSubstring("  240.00  1040     680.0   36.7"));
}

TEST_CASE("fan finds the duty against a resistance", "[cli]") {
    auto r = run({"fan", "--resistance", "0.05", "-"}, fan_curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("against 0.05000 Ns2/m8 the fan runs at 200.00 m3/s and "
                                        "2000 Pa, 600.0 kW at 66.7% efficiency\n"));
    auto stiff = run({"fan", "--resistance", "0.5", "-"}, fan_curve);
    CHECK(stiff.status == 3);
    CHECK_THAT(stiff.out, ContainsSubstring("cannot meet 0.50000"));
}

TEST_CASE("fan scales the curve by the fan laws", "[cli]") {
    auto r = run({"fan", "--speed", "0.9", "--resistance", "0.05", "-"}, fan_curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("scaled to 0.900 of the rated speed at 1.200 kg/m3"));
    CHECK_THAT(r.out, ContainsSubstring("runs at 180.00 m3/s"));
    auto thin = run({"fan", "--density", "1.0", "-"}, fan_curve);
    CHECK_THAT(thin.out, ContainsSubstring("stall at 100.00 m3/s, 2500 Pa"));
}

TEST_CASE("fan refuses what it cannot use", "[cli]") {
    CHECK(run({"fan", "--speed", "0", "-"}, fan_curve).status == 2);
    CHECK(run({"fan", "--resistance", "-1", "-"}, fan_curve).status == 2);
    auto empty = run({"fan", "-"}, "# nothing\n");
    CHECK(empty.status == 1);
    CHECK_THAT(empty.err, ContainsSubstring("no points"));
    auto bad = run({"fan", "-"}, "degree = 2\n40 x\n");
    CHECK(bad.err == "bratticeworks fan: line 2: pressure 'x' is not a number\n");
}

namespace {

const char* const survey_sheet = R"([survey]
name = East side
date = 2025-04-12
[legs]
E1 S1 S2 drop=25 quantity=42.5 l=450 section="rect 5x4"
E2 S2 S3 drop=60 quantity=24
E3 S2 S3 drop=60 quantity=18.0
)";

}  // namespace

TEST_CASE("survey reduces the legs and checks the balance", "[cli]") {
    auto r = run({"survey", "-"}, survey_sheet);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("East side, 2025-04-12\n\n"));
    CHECK_THAT(r.out, ContainsSubstring("  E1      S1    S2  42.50  25.0  1.200  0.01384  0.01384  "
                                        "0.0137  2.12"));
    CHECK_THAT(r.out, ContainsSubstring("\nbalance at stations\n"));
    CHECK_THAT(r.out, ContainsSubstring("  S2       42.50  42.00   0.50  1.2"));
}

TEST_CASE("survey flags a station out of balance", "[cli]") {
    std::string text = survey_sheet;
    text.replace(text.find("quantity=18.0"), 13, "quantity=12.0");
    text += "E4 S3 S4 drop=20 quantity=36\n";
    auto r = run({"survey", "-"}, text);
    CHECK(r.status == 3);
    CHECK_THAT(r.out, ContainsSubstring("check the quantities"));
    CHECK(run({"survey", "--tolerance", "20", "-"}, text).status == 0);
    CHECK(run({"survey", "--tolerance", "0", "-"}, text).status == 2);
}

TEST_CASE("survey writes airway lines for a network file", "[cli]") {
    auto r = run({"survey", "--airways", "-"}, survey_sheet);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("E1 S1 S2 r=0.013841 section=\"area 20.000 per 18.000\"\n"));
    CHECK_THAT(r.out, ContainsSubstring("E2 S2 S3 r=0.104167\n"));
}
