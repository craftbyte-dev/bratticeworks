#pragma once

// What the command line tests share: a way to run the program on words and input, and a small
// mine to run it on.

#include <sstream>
#include <string>
#include <vector>

#include "bratticeworks/cli.hpp"

namespace support {

struct Result {
    int status;
    std::string out;
    std::string err;
};

inline Result run(std::vector<std::string> words, const std::string& input = "") {
    std::istringstream in(input);
    std::ostringstream out;
    std::ostringstream err;
    int status = bw::cli::run(words, in, out, err);
    return {status, out.str(), err.str()};
}

/// Two shafts, two districts and an exhausting main fan whose curve is exactly
/// p = 2000 + 20 Q - 0.1 Q^2, with the east district held at 60 m^3/s.
inline const char* const two_districts = R"([network]
name = Holme Moss
[junctions]
DC-TOP    0  surface
UC-TOP    0  surface
PB     -400
RET    -400
[fan main]
degree = 2
40   2640  280
120  2960  440
200  2000  600
240  1040  680
[airways]
down  DC-TOP PB  r=0.01
west  PB RET     r=0.03 section="rect 5x4"
east  PB RET     r=0.12 fixed=60 note="longwall"
up    RET UC-TOP r=0.01 fan=main
)";

}  // namespace support
