#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bratticeworks/network.hpp"
#include "bratticeworks/solver.hpp"

/// What-if questions put to a solved network: a fan stopped, a door left open, a stopping blown
/// out, an airway driven through. The regulators stay at the openings they were set to, as they
/// would underground, so the answer shows where the air really goes.
namespace bw::scenario {

/// One change to a network.
struct Change {
    enum class Kind {
        stop,        ///< stop a fan; the airway it sits in keeps its own resistance
        speed,       ///< run a fan at a fraction of its speed
        resistance,  ///< set an airway's resistance
        scale,       ///< multiply an airway's resistance
        close,       ///< build a stopping across an airway, of the resistance given
        unfix,       ///< free an airway's fixed quantity, leaving its regulator out
        reverse,     ///< run a fan backwards, as for a fire in an intake
    };
    Kind kind = Kind::resistance;
    std::string target;
    double value = 0;
};

/// The resistance of a well built stopping when none is given, N s^2/m^8.
inline constexpr double default_stopping = 500.0;

/// The share of its forward quantity an axial fan gives when run backwards, when none is given.
inline constexpr double default_reversal = 0.6;

/// Reads a change: "stop main", "speed main 0.85", "resistance E5 0.3", "scale E5 2", "close E5",
/// "close E5 800", "unfix E5", "reverse main" or "reverse main 0.55". Throws bw::InputError for
/// anything else.
Change parse(std::string_view text);

/// The network with each fixed quantity turned into the regulator that held it in the solution:
/// its resistance added to the airway's and the quantity no longer fixed. A fixed quantity that
/// needed a booster is simply freed.
Network freeze(const Network& network, const Solution& solution);

/// The network with the changes made in order. Throws bw::InputError for a change that names a
/// fan or airway the network does not have, or a value it cannot take.
Network apply(const Network& network, const std::vector<Change>& changes);

/// How an airway's air changed between two solutions of networks with the same airways.
struct Difference {
    std::size_t branch = 0;
    double before = 0;  ///< m^3/s
    double after = 0;   ///< m^3/s
    double change() const { return after - before; }
    /// The change as a share of the air before, or nothing when there was none before.
    std::optional<double> relative() const;
    /// Whether the air now runs the other way, both before and after moving at all.
    bool reversed() const;
};

/// The differences for every airway, in the order of the network.
std::vector<Difference> compare(const Solution& before, const Solution& after);

/// The same for networks whose airways may have been turned round, as reversing a fan does:
/// quantities after are given along each airway's direction before.
std::vector<Difference> compare(const Network& before_network, const Solution& before,
                                const Network& after_network, const Solution& after);

}  // namespace bw::scenario
