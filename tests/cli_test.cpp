// The program as a whole: usage, help, versions and exit statuses.

#include <string>
#include <utility>
#include <vector>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/version.hpp"
#include "cli_support.hpp"

using Catch::Matchers::ContainsSubstring;
using Catch::Matchers::StartsWith;
using support::run;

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
    CHECK_THAT(r.out, StartsWith("usage: bratticeworks solve [--junctions] [--meshes] [--imperial] "
                                 "[--newton] [--json | --csv] NETWORK"));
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
          "[--meshes] [--imperial] [--newton] [--json | --csv] NETWORK\n");
    CHECK(run({"solve", "--colour", "-"}).status == 2);
}

TEST_CASE("help files describes every file the program reads", "[cli]") {
    auto r = run({"help", "files"});
    CHECK(r.status == 0);
    for (const char* part : {"NETWORK FILES", "FAN CURVE FILES", "SURVEY FILES", "CHANGES FILES",
                             "[airways]", "section=", "anemometer"}) {
        INFO(part);
        CHECK_THAT(r.out, ContainsSubstring(part));
    }
    CHECK_THAT(run({"help"}).out, ContainsSubstring("'bratticeworks help files'"));
}

TEST_CASE("the linings in the help match the table", "[cli]") {
    auto r = run({"help", "files"});
    for (const auto& l : bw::airway::linings()) {
        INFO(l.name);
        CHECK_THAT(r.out, ContainsSubstring(std::string(l.name) + " " +
                                            bw::fixed(l.friction_factor, 4).substr(0, 5)));
    }
}

TEST_CASE("the version matches the one the build was configured with", "[cli]") {
    auto r = run({"--version"});
    CHECK(r.out == std::string("bratticeworks ") + bw::version + "\n");
    CHECK(std::string(bw::version) == std::to_string(bw::version_major) + "." +
                                          std::to_string(bw::version_minor) + "." +
                                          std::to_string(bw::version_patch));
    CHECK(bw::version_major == 0);
    CHECK(bw::version_minor >= 2);
}

TEST_CASE("every JSON document says what wrote it", "[cli]") {
    std::string stamp = std::string("{\n  \"generator\": \"bratticeworks ") + bw::version + "\",\n";
    const char* curve = "degree = 2\n40 2640 280\n120 2960 440\n200 2000 600\n240 1040 680\n";
    const char* survey = "[legs]\nE1 S1 S2 drop=25 quantity=42.5\n";
    std::vector<std::pair<std::vector<std::string>, std::string>> runs{
        {{"solve", "--json", "-"}, support::two_districts},
        {{"check", "--json", "-"}, support::two_districts},
        {{"scenario", "--json", "--change", "stop main", "-"}, support::two_districts},
        {{"fan", "--json", "-"}, curve},
        {{"survey", "--json", "-"}, survey},
    };
    for (const auto& [words, input] : runs) {
        INFO(words[0]);
        auto r = run(words, input);
        CHECK_THAT(r.out, StartsWith(stamp));
    }
}
