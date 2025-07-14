#pragma once

// What the commands share: their streams, how they read their files and how they print numbers.

#include <cstddef>
#include <istream>
#include <optional>
#include <ostream>
#include <string>
#include <string_view>

#include "args.hpp"
#include "bratticeworks/airway.hpp"
#include "bratticeworks/fan.hpp"
#include "bratticeworks/network.hpp"
#include "bratticeworks/solver.hpp"

namespace bw::cli {

/// The streams a command reads from and writes to.
struct Streams {
    std::istream& in;
    std::ostream& out;
};

/// How a command writes its results.
enum class Format { text, json, csv };

/// Takes --json or --csv from the command line; asking for both is a usage error.
Format take_format(Args& args);

/// Reads a network file, or standard input for "-".
Network load_network(const std::string& path, Streams& io);

/// Reads a fan curve file, or standard input for "-".
FanCurve load_fan(const std::string& path, Streams& io);

/// Solves a network, reporting a network that cannot be solved as bad input.
Solution solved(const Network& n);

/// A number option the command cannot do without.
double required(Args& args, std::string_view name);

/// "1 fan", "2 fans".
std::string count(std::size_t n, std::string_view noun);

/// The id of a branch.
std::string id_of(const Network& n, std::size_t branch);

/// An efficiency as a percentage to one decimal, or "-".
std::string percent(const std::optional<double>& e);

/// A section as the "area A per P" a network file reads.
std::string section_text(const airway::Section& s);

/// "bratticeworks 0.2.0", which every JSON document carries so that a file found later says
/// what wrote it.
std::string generator();

}  // namespace bw::cli
