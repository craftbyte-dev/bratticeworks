#include "bratticeworks/network_reader.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/shock.hpp"
#include "bratticeworks/solver.hpp"
#include "bratticeworks/units.hpp"

using Catch::Approx;
using Catch::Matchers::ContainsSubstring;

namespace {

const char* const small_mine = R"(# A two shaft mine with one district.
[airways]
1    DC-TOP  PB      r=0.004               # downcast shaft
2    PB      E1      k=bolted l=1000 section="rect 5x4"
3    E1      UC-BOT  k=0.012 l=500 section="rect 5x4" shock="bend 90 0" note="old return"
4    UC-BOT  UC-TOP  r=0.003 fan=main
5    PB      E1      r=0.5 fixed=20

[network]
name = Little Pit
density = 1.2

[junctions]
DC-TOP   152  surface
UC-TOP   160  SURFACE
PB      -398
E1      -410
UC-BOT  -405

[fan main]
degree = 2
# m3/s  Pa    kW
40      2640  280
120     2960  440
200     2000  600
240     1040  680
)";

std::string with(std::string text, const std::string& line, const std::string& after) {
    auto at = text.find(after);
    REQUIRE(at != std::string::npos);
    text.insert(at + after.size(), "\n" + line);
    return text;
}

}  // namespace

TEST_CASE("a network file is read in any order of sections", "[reader]") {
    auto n = bw::read_network(small_mine);
    CHECK(n.name == "Little Pit");
    CHECK(n.density == 1.2);
    REQUIRE(n.junctions().size() == 5);
    CHECK(n.junction(1).surface);
    CHECK(n.junction(1).elevation == 160);
    CHECK_FALSE(n.junction(2).surface);
    REQUIRE(n.branches().size() == 5);
    REQUIRE(n.fans().size() == 1);
    CHECK(n.fan(0).curve.pressure(100) == Approx(3000).epsilon(1e-9));
    CHECK(n.fan(0).curve.power(200) == Approx(600).epsilon(1e-9));
}

TEST_CASE("airway resistances add friction and shock", "[reader]") {
    auto n = bw::read_network(small_mine);
    CHECK(n.branch(0).resistance == Approx(0.004));
    CHECK_FALSE(n.branch(0).area.has_value());
    // A kilometre of bolted 5 by 4 drive is 0.027.
    CHECK(n.branch(1).resistance == Approx(0.027));
    CHECK(n.branch(1).area == 20.0);
    CHECK(n.branch(1).length == 1000.0);
    double bend = bw::shock::resistance(1.2, 20.0);
    CHECK(n.branch(2).resistance == Approx(0.0135 + bend));
    CHECK(n.branch(2).note == "old return");
    CHECK(n.branch(3).fan == 0);
    CHECK(n.branch(4).fixed_quantity == 20.0);
}

TEST_CASE("the network's density scales the Atkinson resistances", "[reader]") {
    std::string text = small_mine;
    auto at = text.find("density = 1.2");
    text.replace(at, 13, "density = 1.08");
    auto n = bw::read_network(text);
    CHECK(n.branch(1).resistance == Approx(0.027 * 0.9));
    // A measured resistance is taken as it stands.
    CHECK(n.branch(0).resistance == Approx(0.004));
}

TEST_CASE("a network read from a file can be solved", "[reader]") {
    auto n = bw::read_network(small_mine);
    auto s = bw::solve(n);
    CHECK(s.quantity[4] == Approx(20.0));
    CHECK(s.quantity[3] == Approx(s.quantity[1] + 20.0).epsilon(1e-9));
}

TEST_CASE("errors in a network file name their line", "[reader]") {
    struct Case {
        std::string line;
        std::string after;
        std::string message;
    };
    std::vector<Case> cases{
        {"9 PB XX r=0.1", "[airways]", "line 3: unknown junction 'XX'"},
        {"9 PB E1", "[airways]", "line 3: airway 9 has no resistance"},
        {"9 PB E1 k=0.01 l=100", "[airways]", "needs k=, l= and section= together"},
        {"9 PB E1 k=0.01 section=\"rect 2x2\"", "[airways]", "needs k=, l= and section="},
        {"9 PB E1 r=1 area=4 section=\"rect 2x2\"", "[airways]", "both a section and an area"},
        {"9 PB E1 r=1 area=0", "[airways]", "area must be positive"},
        {"9 PB E1 r=0.1 colour=red", "[airways]", "unknown airway field 'colour'"},
        {"9 PB E1 r=0.1 stray", "[airways]", "expected key=value"},
        {"9 PB E1 r=-0.1", "[airways]", "cannot be negative"},
        {"9 PB E1 r=0.1 fan=booster", "[airways]", "unknown fan 'booster'"},
        {"9 PB E1 r=0.1 shock=entry", "[airways]", "needs a section for its entry loss"},
        {"9 PB E1 r=0.1 fixed=0", "[airways]", "fixed quantity must be positive"},
        {"9 PB E1 r=0.1 note=\"open", "[airways]", "line 3: a quote is never closed"},
        {"9 PB", "[airways]", "needs an id, a from junction and a to junction"},
        {"colour = red", "[network]", "unknown network setting 'colour'"},
        {"density = -1", "[network]", "density must be positive"},
        {"just words", "[network]", "expected key = value"},
        {"X1 -400 shaft", "[junctions]", "expected 'surface'"},
        {"X1", "[junctions]", "a junction is a name"},
        {"PB -300", "[junctions]", "junction 'PB' is defined twice"},
        {"rpm = 740", "[fan main]", "unknown fan setting 'rpm'"},
        {"speed = 0", "[fan main]", "speed ratio must be positive"},
        {"degree = 9", "[fan main]", "degree is 1 to 5"},
        {"100", "[fan main]", "a fan point is a quantity"},
        {"[regulators]", "[fan main]", "unknown section [regulators]"},
        {"[airways", "[fan main]", "a section header ends with ']'"},
    };
    for (const auto& c : cases) {
        INFO(c.line);
        CHECK_THROWS_WITH(bw::read_network(with(small_mine, c.line, c.after)),
                          ContainsSubstring(c.message));
    }
}

TEST_CASE("a fan curve the points cannot fit is reported at its section", "[reader]") {
    std::string text =
        "[fan tiny]\n40 100\n[junctions]\nA 0 surface\nB -10\n[airways]\n1 A B r=1\n";
    CHECK_THROWS_WITH(bw::read_network(text), ContainsSubstring("line 1: a curve of degree 3"));
}

TEST_CASE("text outside a section and empty networks are refused", "[reader]") {
    CHECK_THROWS_WITH(bw::read_network("name = x\n"),
                      ContainsSubstring("line 1: everything in a network file belongs"));
    CHECK_THROWS_WITH(bw::read_network("# nothing\n[junctions]\nA 0\n"),
                      ContainsSubstring("no airways"));
    CHECK_THROWS_WITH(bw::read_network_file("no/such/network.ini"),
                      ContainsSubstring("cannot open"));
}

TEST_CASE("an imperial network file is read into metric", "[reader]") {
    auto n = bw::read_network(R"([airways]
1  TOP  BOT  r=2.5
2  BOT  E1   k=65 l=3000 section="rect 16x13" fixed=60000
3  E1   TOP  r=1.0 fan=main shock="expansion 100 200"
[junctions]
TOP  500  surface
BOT  -820
E1   -835
[network]
units = imperial
density = 0.075
[fan main]
degree = 2
50000   6.0  80
100000  5.5  120
150000  4.0  150
)");
    CHECK(n.junction(1).elevation == Approx(bw::units::metres(-820)));
    CHECK(n.density == Approx(bw::units::kilograms_per_cubic_metre(0.075)));
    CHECK(n.branch(0).resistance == Approx(bw::units::resistance_si(2.5)));
    CHECK(n.branch(1).area == Approx(bw::units::square_metres(208)));
    CHECK(n.branch(1).length == Approx(bw::units::metres(3000)));
    CHECK(n.branch(1).fixed_quantity == Approx(bw::units::cubic_metres_per_second(60000)));
    auto section = bw::airway::Section{bw::units::square_metres(208), bw::units::metres(58)};
    CHECK(n.branch(1).resistance ==
          Approx(bw::airway::resistance(bw::units::friction_factor_si(65), bw::units::metres(3000),
                                        section, n.density)));
    double q = bw::units::cubic_metres_per_second(100000);
    CHECK(n.fan(0).curve.pressure(q) == Approx(bw::units::pascals_from_inches(5.5)).epsilon(1e-6));
    CHECK(n.fan(0).curve.power(q) == Approx(bw::units::kilowatts(120)).epsilon(1e-6));
    double expansion = bw::shock::resistance(0.25, bw::units::square_metres(100), n.density);
    CHECK(n.branch(2).resistance == Approx(bw::units::resistance_si(1.0) + expansion));
}

TEST_CASE("units must be named properly", "[reader]") {
    CHECK_THROWS_WITH(bw::read_network("[network]\nunits = cubits\n"),
                      ContainsSubstring("line 2: units are metric or imperial, not 'cubits'"));
    auto metric = bw::read_network(
        "[network]\nunits = metric\n[junctions]\nA 0 surface\nB -5\n"
        "[airways]\n1 A B r=1\n");
    CHECK(metric.junction(1).elevation == -5);
}

TEST_CASE("a fan curve on its own can be imperial", "[reader]") {
    auto c = bw::read_fan_curve("units = imperial\ndegree = 1\n50000 6\n150000 4\n");
    CHECK(c.pressure(bw::units::cubic_metres_per_second(100000)) ==
          Approx(bw::units::pascals_from_inches(5.0)));
    CHECK_THROWS_WITH(bw::read_fan_curve("degree = 1\n50000 6\nunits = imperial\n150000 4\n"),
                      ContainsSubstring("before its points"));
    CHECK_THROWS_WITH(bw::read_network("[fan main]\nunits = imperial\n"),
                      ContainsSubstring("unknown fan setting 'units'"));
}

namespace {

/// A directory of its own under the system's temporary directory, removed afterwards. Each test
/// names its own, since ctest runs them side by side.
struct Scratch {
    std::filesystem::path dir;
    explicit Scratch(const std::string& name)
        : dir(std::filesystem::temp_directory_path() / ("bratticeworks-" + name)) {
        std::error_code ignored;
        std::filesystem::remove_all(dir, ignored);
        std::filesystem::create_directories(dir / "curves");
    }
    ~Scratch() {
        std::error_code ignored;
        std::filesystem::remove_all(dir, ignored);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    void write(const std::string& name, const std::string& text) const {
        std::ofstream(dir / name, std::ios::binary) << text;
    }
};

const char* const curve_file = "degree = 2\n40 2640 280\n120 2960 440\n200 2000 600\n";

const char* const uses_file = R"([junctions]
DC 0 surface
UC 0 surface
PB -400
[fan main]
file = curves/main.txt
[airways]
1 DC PB r=0.02
2 PB UC r=0.03 fan=main
)";

}  // namespace

TEST_CASE("a fan curve can live in a file of its own", "[reader]") {
    Scratch s("curve-file");
    s.write("curves/main.txt", curve_file);
    s.write("mine.ini", uses_file);
    auto n = bw::read_network_file(s.dir / "mine.ini");
    CHECK(n.fan(0).curve.pressure(100) == Approx(3000).epsilon(1e-9));
    // Read from text, the file is found relative to the directory given.
    auto m = bw::read_network(uses_file, s.dir);
    CHECK(m.fan(0).curve.pressure(100) == Approx(3000).epsilon(1e-9));
}

TEST_CASE("a fan can run slower than its curve", "[reader]") {
    Scratch s("fan-speed");
    s.write("curves/main.txt", curve_file);
    std::string text = uses_file;
    text.replace(text.find("file = curves/main.txt"), 22, "file = curves/main.txt\nspeed = 0.9");
    auto n = bw::read_network(text, s.dir);
    CHECK(n.fan(0).curve.speed_ratio() == Approx(0.9));
    CHECK(n.fan(0).curve.pressure(90) == Approx(0.81 * 3000).epsilon(1e-9));
}

TEST_CASE("fan curve files that cannot be used are reported", "[reader]") {
    Scratch s("bad-curve-file");
    CHECK_THROWS_WITH(bw::read_network(uses_file, s.dir),
                      ContainsSubstring("line 5: fan main: cannot open "));
    s.write("curves/main.txt", "degree = 2\n40 x\n");
    CHECK_THROWS_WITH(bw::read_network(uses_file, s.dir),
                      ContainsSubstring("curves/main.txt: line 2: pressure 'x' is not a number"));
    std::string both = uses_file;
    both.replace(both.find("file = curves/main.txt"), 22, "file = curves/main.txt\n40 2640");
    CHECK_THROWS_WITH(bw::read_network(both, s.dir), ContainsSubstring("not both"));
    std::string after = uses_file;
    after.replace(after.find("file = curves/main.txt"), 22, "40 2640\nfile = curves/main.txt");
    CHECK_THROWS_WITH(bw::read_network(after, s.dir), ContainsSubstring("not both"));
    CHECK_THROWS_WITH(bw::read_fan_curve("file = other.txt\n"),
                      ContainsSubstring("unknown fan setting 'file'"));
}

TEST_CASE("fan points pasted from a spreadsheet read like any other", "[reader]") {
    auto spaced = bw::read_fan_curve("degree = 2\n40 2640 280\n120 2960 440\n200 2000 600\n");
    auto pasted = bw::read_fan_curve("degree = 2\n40,2640,280\n120, 2960, 440\n200,2000,600,\n");
    CHECK(pasted.pressure(150) == Approx(spaced.pressure(150)));
    CHECK(pasted.power(150) == Approx(*spaced.power(150)));
    CHECK_THROWS_WITH(bw::read_fan_curve("degree = 1\n40,,280\n120,2960\n"),
                      ContainsSubstring("line 2: pressure '' is not a number"));
}

TEST_CASE("network files saved on Windows read the same", "[reader]") {
    std::string unix_text = small_mine;
    std::string windows = "\xEF\xBB\xBF";
    for (char c : unix_text) {
        if (c == '\n') {
            windows += "\r\n";
        } else {
            windows += c;
        }
    }
    auto a = bw::read_network(unix_text);
    auto b = bw::read_network(windows);
    REQUIRE(a.branches().size() == b.branches().size());
    for (std::size_t i = 0; i < a.branches().size(); ++i) {
        CHECK(a.branch(i).id == b.branch(i).id);
        CHECK(a.branch(i).resistance == b.branch(i).resistance);
        CHECK(a.branch(i).note == b.branch(i).note);
    }
    CHECK(b.junction(0).name == "DC-TOP");
    CHECK(b.name == "Little Pit");
}

TEST_CASE("velocity limits are read with the airway", "[reader]") {
    auto n =
        bw::read_network("[junctions]\nA 0 surface\nB -5\n[airways]\n1 A B r=1 vmin=0.5 vmax=4\n");
    CHECK(n.branch(0).min_velocity == 0.5);
    CHECK(n.branch(0).max_velocity == 4.0);
    CHECK_THROWS_WITH(
        bw::read_network("[junctions]\nA 0 surface\nB -5\n[airways]\n1 A B r=1 vmax=0\n"),
        ContainsSubstring("velocity limit must be positive"));
    CHECK_THROWS_WITH(
        bw::read_network("[junctions]\nA 0 surface\nB -5\n[airways]\n1 A B r=1 vmin=5 vmax=4\n"),
        ContainsSubstring("leave no room"));
}
