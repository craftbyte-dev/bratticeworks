#pragma once

#include <iostream>
#include <string>
#include <vector>

namespace bw::cli {

/// Runs the bratticeworks command line on the words after the program name and returns the exit
/// status: 0 when the command ran, 1 when its input could not be read and 2 for a command line
/// that cannot be run. A file argument of "-" reads standard input from `in`.
int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err);

}  // namespace bw::cli
