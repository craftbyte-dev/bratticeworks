#pragma once

#include <cstddef>
#include <optional>
#include <vector>

#include "bratticeworks/network.hpp"
#include "bratticeworks/solver.hpp"

/// What follows from a solved network: the pressure at each junction, the duty of each fan and
/// the power the air takes.
namespace bw {

/// The pressure at each junction relative to the outside atmosphere at the same elevation, Pa, in
/// the order of the network's junctions. Junctions below an exhausting fan read negative. A network
/// with no surface junction is referred to its first junction instead.
std::vector<double> junction_pressures(const Network& network, const Solution& solution);

/// What a fan is doing.
struct FanDuty {
    std::size_t fan = 0;
    std::size_t branch = 0;
    double quantity = 0;                ///< m^3/s
    double pressure = 0;                ///< fan pressure, Pa
    double air_power = 0;               ///< kW given to the air
    std::optional<double> shaft_power;  ///< kW, when the curve gives power
    std::optional<double> efficiency;
    double system_resistance = 0;  ///< the resistance the fan sees, p / Q^2
    bool stalled = false;          ///< running at less than its stall quantity
    bool off_curve = false;        ///< beyond the points the curve was fitted to
};

/// The duty of every fan in the network.
std::vector<FanDuty> fan_duties(const Network& network, const Solution& solution);

/// The power lost to friction and shock in a branch, kW.
double air_power(double pressure, double quantity);

/// The area of a sharp edged hole that would pass the same air at the same pressure as a mine of
/// this resistance, m^2. Engineers compare mines by it.
double equivalent_orifice(double resistance, double density = 1.2);

/// The air velocity in a branch, m/s, when its area is known.
std::optional<double> velocity(const Network& network, const Solution& solution,
                               std::size_t branch);

}  // namespace bw
