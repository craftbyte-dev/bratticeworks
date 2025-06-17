#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "bratticeworks/network.hpp"
#include "bratticeworks/survey.hpp"

namespace bw {

/// One airway whose resistance a survey replaced.
struct Recalibrated {
    std::size_t branch = 0;
    std::size_t leg = 0;
    double before = 0;  ///< the network's resistance, N s^2/m^8
    double after = 0;   ///< the surveyed resistance at the airway's density
    double ratio() const { return before > 0 ? after / before : 0; }
};

/// A network brought into line with a survey.
struct Calibration {
    Network network;
    std::vector<Recalibrated> changed;
    /// Legs of the survey that match no airway of the network, by index.
    std::vector<std::size_t> unmatched;
};

/// Replaces the resistance of every airway a survey leg measured with what the leg reduced to,
/// brought from standard density to the density of the airway's air. A leg matches an airway
/// with its id that joins the same two junctions, either way round. Airways with a fan keep
/// their resistance, since a gauge across a fan reads the fan.
Calibration calibrate(const Network& network, const Survey& survey);

}  // namespace bw
