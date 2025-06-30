// The calculators: air, methane, diesel, fumes, size and ladder.

#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "cli_support.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;
using support::run;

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

TEST_CASE("mix works out the air where streams meet", "[cli]") {
    auto r = run({"mix", "--stream", "30:10:7", "--stream", "10:30:25", "--pressure", "101000"});
    INFO(r.out);
    REQUIRE(r.status == 0);
    CHECK_THAT(r.out, ContainsSubstring("  40.00"));
    CHECK_THAT(r.out, ContainsSubstring("\nthe mixed air is "));
    CHECK(run({"mix", "--stream", "30:10:7"}).status == 2);
    CHECK(run({"mix", "--stream", "30:10", "--stream", "10:30:25"}).status == 2);
    CHECK(run({"mix", "--stream", "30:a:7", "--stream", "10:30:25"}).status == 2);
    CHECK(run({"mix", "--stream", "30:10:12", "--stream", "10:30:25"}).status == 1);
}
