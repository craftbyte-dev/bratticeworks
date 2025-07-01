#pragma once

#include "bratticeworks/network.hpp"
#include "bratticeworks/solver.hpp"

namespace bw {

/// The figures an engineer quotes for a network as a whole.
struct NetworkSummary {
    int airways = 0;
    int junctions = 0;
    int fans = 0;
    int regulators = 0;                     ///< fixed quantities held by a regulator
    int boosters_needed = 0;                ///< fixed quantities the split cannot pass unaided
    double length = 0;                      ///< m of airway whose length is known
    double intake = 0;                      ///< m^3/s entering from the surface
    double fan_air_power = 0;               ///< kW the fans give the air
    std::optional<double> fan_shaft_power;  ///< kW at the fan shafts, when every curve gives it
    double regulator_power = 0;             ///< kW the regulators throw away
    double friction_power = 0;              ///< kW lost in the airways themselves
    /// The resistance the whole mine presents, the main fan's pressure over its quantity
    /// squared, when there is exactly one fan.
    std::optional<double> mine_resistance;
    std::optional<double> equivalent_orifice;  ///< m^2, from the mine resistance
};

/// Sums up a solved network.
NetworkSummary summarise(const Network& network, const Solution& solution);

}  // namespace bw
