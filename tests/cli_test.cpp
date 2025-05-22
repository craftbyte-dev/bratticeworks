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
    CHECK_THAT(r.out, StartsWith("usage: bratticeworks solve [--junctions] [--imperial] [--json | "
                                 "--csv] NETWORK"));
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
          "[--imperial] [--json | --csv] NETWORK\n");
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

TEST_CASE("methane prints the air an emission needs", "[cli]") {
    auto r = run({"methane", "--emission", "0.5"});
    REQUIRE(r.status == 0);
    CHECK(r.out == "0.500 m3/s of methane held to 1.00% needs 49.50 m3/s of air\n");
    auto dirty = run({"methane", "--emission", "0.5", "--limit", "1.25", "--intake", "0.1"});
    CHECK_THAT(dirty.out, ContainsSubstring("needs 42.93 m3/s"));
}

TEST_CASE("methane judges the layering at the roof", "[cli]") {
    auto slow = run({"methane", "--emission", "0.1", "--width", "5", "--velocity", "1"});
    CHECK(slow.status == 3);
    CHECK_THAT(slow.out, ContainsSubstring("layering number is 2.25: the gas will lie in a layer"));
    auto middling = run({"methane", "--emission", "0.1", "--width", "5", "--velocity", "1.5"});
    CHECK(middling.status == 0);
    CHECK_THAT(middling.out, ContainsSubstring("layering number is 3.38: layers may form"));
    auto crawl = run({"methane", "--emission", "0.4", "--width", "5", "--velocity", "0.5"});
    CHECK(crawl.status == 3);
    CHECK_THAT(crawl.out, ContainsSubstring("lie in a layer along the roof"));
    auto brisk = run({"methane", "--emission", "0.1", "--width", "5", "--velocity", "3"});
    CHECK(brisk.status == 0);
    CHECK_THAT(brisk.out, ContainsSubstring("the air mixes the gas away"));
    CHECK_THAT(brisk.out, ContainsSubstring("a layering number of 5 needs 2.22 m/s"));
    CHECK(run({"methane", "--emission", "0.1", "--width", "5"}).status == 2);
    CHECK(run({"methane"}).status == 2);
    auto over = run({"methane", "--emission", "0.1", "--intake", "1.5"});
    CHECK(over.status == 1);
    CHECK_THAT(over.err, ContainsSubstring("at or over the 1% limit"));
}

TEST_CASE("diesel adds up a fleet", "[cli]") {
    auto r = run({"diesel", "250", "180", "120"});
    REQUIRE(r.status == 0);
    CHECK(r.out == "3 engines need 33.00 m3/s at 0.060 m3/s per kW\n");
    auto w = run({"diesel", "--weighted", "--per-kw", "0.05", "250", "180", "120"});
    CHECK_THAT(w.out, StartsWith("3 engines need 22.25 m3/s at 0.050 m3/s per kW, the largest"));
    CHECK(run({"diesel"}).status == 2);
    CHECK(run({"diesel", "loader"}).status == 2);
    CHECK(run({"diesel", "-250"}).status == 1);
}

TEST_CASE("fumes prints the clearance", "[cli]") {
    auto r =
        run({"fumes", "--volume", "1200", "--quantity", "4", "--start", "2000", "--target", "25"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("2000 ppm clears to 25 ppm in 21.9 minutes\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n        5   735.8\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n     21.9    25.0\n"));
    CHECK(run({"fumes", "--volume", "1200"}).status == 2);
    CHECK(run({"fumes", "--volume", "1200", "--quantity", "4", "--start", "2000", "--target", "25",
               "--every", "0"})
              .status == 2);
    CHECK(run({"fumes", "--volume", "1200", "--quantity", "4", "--start", "20", "--target", "25"})
              .status == 1);
}

TEST_CASE("duct finds the fan duty for the face", "[cli]") {
    auto r = run({"duct", "--length", "500", "--diameter", "0.9", "--face", "5", "--leakage",
                  "0.05", "--every", "100"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("500 m of 0.90 m duct: the fan passes "));
    CHECK_THAT(r.out, ContainsSubstring("5.00 m3/s reaches the face"));
    CHECK_THAT(r.out, ContainsSubstring("\n         100  5.10  450\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n         500  5.00   37\n"));
}

TEST_CASE("duct runs a fan curve down the duct", "[cli]") {
    const char* curve = "degree = 2\n2 2920\n4 2680\n6 2280\n8 1720\n10 1000\n";
    auto r = run({"duct", "--length", "500", "--diameter", "0.9", "--fan", "-"}, curve);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("100.0% of it"));
    CHECK(run({"duct", "--length", "500", "--diameter", "0.9"}).status == 2);
    CHECK(run({"duct", "--length", "500", "--diameter", "0.9", "--face", "5", "--fan", "-"}, curve)
              .status == 2);
    CHECK(run({"duct", "--length", "500", "--diameter", "0.9", "--face", "5", "--every", "0"})
              .status == 2);
    CHECK(run({"duct", "--length", "500", "--diameter", "0", "--face", "5"}).status == 1);
}

TEST_CASE("size finds the cheapest airway", "[cli]") {
    auto r = run({"size", "--quantity", "100"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("100.0 m3/s over 1000 m at k = 0.0120: the cheapest airway is "));
    CHECK_THAT(r.out, ContainsSubstring("16.8 m2, 4.09 x 4.09 m\nair at 5.97 m/s, 417 Pa"));
    CHECK_THAT(r.out, ContainsSubstring(" to ventilate\n\n"));
    CHECK_THAT(r.out, ContainsSubstring("  16.8  4.09 x 4.09 m  5.97   417"));
    CHECK_THAT(r.out, ContainsSubstring("cheapest\n"));
    auto shaft = run({"size", "--quantity", "100", "--shaft", "--k", "shaft"});
    CHECK_THAT(shaft.out, ContainsSubstring("m diameter"));
    CHECK_THAT(shaft.out, ContainsSubstring("at k = 0.0350"));
    CHECK(run({"size", "--quantity", "100", "--k", "silk"}).status == 2);
    CHECK(run({"size", "--quantity", "100", "--years", "7.5"}).status == 2);
    CHECK(run({"size"}).status == 2);
    CHECK(run({"size", "--quantity", "100", "--efficiency", "150"}).status == 1);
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

TEST_CASE("fan combines two curves", "[cli]") {
    auto r = run({"fan", "--parallel", "-", "--resistance", "0.01", "-"}, fan_curve);
    INFO(r.out + r.err);
    // Standard input can only be read once, so the second curve must come from a file.
    CHECK(r.status == 1);
    CHECK(run({"fan", "--series", "a", "--parallel", "b", "-"}, fan_curve).status == 2);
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

TEST_CASE("air prints the state of the air", "[cli]") {
    auto r = run({"air", "--pressure", "100000", "--dry", "25", "--wet", "20"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("  relative humidity                 63.6  %\n"));
    CHECK_THAT(r.out, ContainsSubstring("  density                         1.1596  kg/m3\n"));
    auto rh = run({"air", "--dry", "30", "--humidity", "50"});
    CHECK_THAT(rh.out, ContainsSubstring("relative humidity                 50.0  %"));
    auto dry = run({"air", "--dry", "30"});
    CHECK_THAT(dry.out, ContainsSubstring("relative humidity                  0.0  %"));
}

TEST_CASE("air follows the air down a shaft", "[cli]") {
    auto r = run({"air", "--pressure", "100000", "--dry", "20", "--wet", "15", "--depth", "1000",
                  "--gradient", "2.5", "--surface-rock", "16"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("1000 m down a shaft, compressed without heat"));
    CHECK_THAT(r.out, ContainsSubstring("  dry bulb at the foot              29.8  C\n"));
    CHECK_THAT(r.out, ContainsSubstring("  virgin rock at the foot           41.0  C\n"));
    auto measured = run({"air", "--dry", "20", "--depth", "500", "--bottom-dry", "24"});
    CHECK_THAT(measured.out, ContainsSubstring("500 m down a shaft\n"));
    CHECK(run({"air", "--dry", "20", "--wet", "15", "--humidity", "50"}).status == 2);
    CHECK(run({"air", "--dry", "20", "--gradient", "2"}).status == 2);
    CHECK(run({"air", "--dry", "20", "--wet", "25"}).status == 1);
    CHECK(run({"air"}).status == 2);
}

TEST_CASE("ladder prints the leakage along a pair of airways", "[cli]") {
    std::vector<std::string> words{"ladder",   "--crosscuts", "12",         "--intake", "0.002",
                                   "--return", "0.003",       "--stopping", "50",       "--face",
                                   "0.05",     "--quantity",  "20"};
    auto r = run(words);
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, StartsWith("20.00 m3/s at the face needs "));
    CHECK_THAT(r.out, ContainsSubstring("reaches the face\n\n"));
    CHECK_THAT(r.out, ContainsSubstring("\n         1  "));
    CHECK_THAT(r.out, ContainsSubstring("\n        12  "));
    CHECK_THAT(r.out, !ContainsSubstring("\n         2  "));
    words.push_back("--all");
    CHECK_THAT(run(words).out, ContainsSubstring("\n         2  "));
    CHECK(run({"ladder", "--crosscuts", "1.5", "--intake", "0.002", "--return", "0.003",
               "--stopping", "50", "--face", "0.05", "--quantity", "20"})
              .status == 2);
    auto none = run({"ladder", "--crosscuts", "0", "--intake", "0.002", "--return", "0.003",
                     "--stopping", "50", "--face", "0.05", "--quantity", "20"});
    CHECK_THAT(none.out, ContainsSubstring("100.0% reaches the face\n"));
}
