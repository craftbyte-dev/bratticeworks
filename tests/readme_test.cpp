// The README promises commands and files; hold it to them.

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/lines.hpp"
#include "bratticeworks/network_reader.hpp"
#include "bratticeworks/text.hpp"
#include "cli_support.hpp"

namespace {

const std::filesystem::path root = std::filesystem::path(BRATTICEWORKS_EXAMPLES).parent_path();

/// The command lines the README shows, as their words.
std::vector<std::vector<std::string>> readme_commands() {
    static const std::string readme = bw::text::read_file(root / "README.md");
    std::vector<std::vector<std::string>> out;
    for (const auto& [number, line] : bw::text::lines(readme)) {
        auto words = bw::text::tokens(line);
        if (line.starts_with("    bratticeworks ") && words.size() >= 2) {
            out.emplace_back(words.begin() + 1, words.end());
        }
    }
    return out;
}

}  // namespace

TEST_CASE("every command the README shows is a command", "[readme]") {
    auto commands = readme_commands();
    REQUIRE(commands.size() >= 15);
    std::set<std::string> seen;
    for (const auto& words : commands) {
        INFO(words[0]);
        CHECK(support::run({"help", words[0]}).status == 0);
        seen.insert(words[0]);
    }
    // And every command is shown at least once.
    auto help = support::run({"help"});
    for (const auto& [number, line] : bw::text::lines(help.out)) {
        auto f = bw::text::fields(line);
        if (line.starts_with("  ") && !f.empty() && f[0] != "Run") {
            INFO(f[0]);
            CHECK(seen.count(std::string(f[0])) == 1);
        }
    }
}

TEST_CASE("every file the README names is there", "[readme]") {
    for (const auto& words : readme_commands()) {
        for (const auto& w : words) {
            if (w.starts_with("examples/")) {
                INFO(w);
                CHECK(std::filesystem::exists(root / w));
            }
        }
    }
}

TEST_CASE("the README's own commands run", "[readme]") {
    for (auto words : readme_commands()) {
        // Paths are relative to the repository; writing files is left to the user.
        if (std::find(words.begin(), words.end(), "--out") != words.end()) {
            continue;
        }
        for (auto& w : words) {
            if (w.starts_with("examples/")) {
                w = (root / w).string();
            }
        }
        INFO(words[0]);
        auto r = support::run(words);
        CHECK((r.status == 0 || r.status == 3));
    }
}

TEST_CASE("the README's network file reads", "[readme]") {
    const std::string readme = bw::text::read_file(root / "README.md");
    auto start = readme.find("    [network]\n    name = Holme Moss");
    REQUIRE(start != std::string::npos);
    auto end = readme.find("\n\n## ", start);
    std::string block;
    for (const auto& [number, line] :
         bw::text::lines(std::string_view(readme).substr(start, end - start))) {
        block += std::string(line.size() >= 4 ? line.substr(4) : line) + "\n";
    }
    // Its fan curve lives beside the Beacon Hill example.
    auto n = bw::read_network(block, root / "examples" / "beacon-hill");
    CHECK(n.name == "Holme Moss");
    CHECK(n.branches().size() == 4);
}
