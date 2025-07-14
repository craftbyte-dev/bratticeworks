#pragma once

#include <string>
#include <vector>

#include "bratticeworks/network.hpp"
#include "bratticeworks/solver.hpp"

namespace bw {

/// Limits a solved network is held to.
struct CheckLimits {
    double min_velocity = 0.25;   ///< m/s below which an airway is taken as stagnant
    double max_velocity = 6.0;    ///< m/s above which dust lifts and travel is unpleasant
    double still = 0.05;          ///< m^3/s below which an airway carries no air worth naming
    double min_efficiency = 0.5;  ///< a fan less efficient than this wastes its power
};

/// Something about a solved network the engineer should look at.
struct Finding {
    enum class Level { note, warning, problem };
    Level level = Level::note;
    std::string subject;  ///< the airway, junction or fan concerned
    std::string message;
};

/// Looks over a solved network for:
///
/// - air moving slower or faster than the limits, where the airway's area is known; an airway's
///   own limits, as a shaft or a belt road may have, take the place of the usual ones
/// - airways carrying almost nothing, and airways running backwards to how they were drawn
/// - junctions only one airway reaches, which no air can pass through
/// - fans running stalled or off the end of their curves, or so far from their best point that
///   they waste power, where their curves give it
/// - fixed quantities the split cannot pass without a booster fan
/// - air going round a closed loop underground without reaching the surface, which a fan in the
///   loop would recirculate
///
/// Problems come first, then warnings, then notes, each in the order of the network.
std::vector<Finding> check(const Network& network, const Solution& solution,
                           const CheckLimits& limits = {});

/// Looks over a network before it is solved for what reads correctly but is likely a mistake:
///
/// - fans defined but installed in no airway
/// - junctions no airway reaches
/// - airways with no resistance and no fan, which short out whatever they run beside
/// - two airways between the same junctions with the same resistance, often an airway entered
///   twice
///
/// Problems come first, then warnings, then notes.
std::vector<Finding> lint(const Network& network);

/// "note", "warning" or "problem".
const char* level_name(Finding::Level level);

}  // namespace bw
