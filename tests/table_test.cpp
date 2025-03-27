#include "bratticeworks/table.hpp"

#include <sstream>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "args.hpp"

TEST_CASE("tables pad columns and drop trailing spaces", "[table]") {
    bw::Table t;
    t.column("airway", bw::Table::Align::left)
        .column("m3/s")
        .column("note", bw::Table::Align::left);
    t.row({"E5", "42.5"});
    t.row({"MAIN-RETURN", "7.25", "regulated"});
    std::ostringstream out;
    t.print(out);
    CHECK(out.str() ==
          "  airway       m3/s  note\n"
          "  ----------------------------\n"
          "  E5           42.5\n"
          "  MAIN-RETURN  7.25  regulated\n");
    CHECK(t.rows() == 2);
    CHECK_THROWS_AS(t.row({"1", "2", "3", "4"}), std::logic_error);
}

TEST_CASE("fixed numbers never print a negative zero", "[table]") {
    CHECK(bw::fixed(2.345, 1) == "2.3");
    CHECK(bw::fixed(-0.04, 1) == "0.0");
    CHECK(bw::fixed(-0.4, 0) == "0");
    CHECK(bw::fixed(-1.5, 1) == "-1.5");
    CHECK(bw::fixed_or_dash(std::nullopt, 1) == "-");
    CHECK(bw::fixed_or_dash(12.0, 0) == "12");
}

TEST_CASE("options are taken by name and the rest is left", "[args]") {
    bw::cli::Args a({"mine.ini", "--density", "1.18", "--json", "--fan=main"});
    CHECK(a.number("density") == 1.18);
    CHECK(a.option("fan") == "main");
    CHECK(a.flag("json"));
    CHECK_FALSE(a.flag("csv"));
    CHECK_FALSE(a.option("missing").has_value());
    CHECK(a.finish(1, 1) == std::vector<std::string>{"mine.ini"});
}

TEST_CASE("bad options are usage errors", "[args]") {
    using bw::cli::Args;
    using bw::cli::UsageError;
    CHECK_THROWS_AS(Args({"--density"}).option("density"), UsageError);
    CHECK_THROWS_AS(Args({"--density="}).option("density"), UsageError);
    CHECK_THROWS_AS(Args({"--density", "thin"}).number("density"), UsageError);
    CHECK_THROWS_AS(Args({"mine.ini", "--colour"}).finish(1, 1), UsageError);
    CHECK_THROWS_AS(Args({}).finish(1, 1), UsageError);
    CHECK_THROWS_AS(Args({"a", "b"}).finish(1, 1), UsageError);
    CHECK(Args({"-", "-12"}).finish(2, 2).size() == 2);
}

TEST_CASE("cells that need quoting are quoted", "[table]") {
    bw::Table t;
    t.column("a").column("b");
    t.row({"say \"hi\"", " padded"});
    std::ostringstream out;
    t.print_csv(out);
    CHECK(out.str() == "a,b\n\"say \"\"hi\"\"\",\" padded\"\n");
}
