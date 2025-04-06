#pragma once

/// Regulators: the hole in a door or stopping that throttles a split to the quantity it is set
/// for. The air jets through the hole, contracts to a vena contracta and then loses the
/// difference between the jet's velocity pressure and the airway's.
namespace bw::regulator {

/// The coefficient of contraction of a sharp edged hole in a plate.
inline constexpr double contraction = 0.65;

/// The pressure a hole of an area drops when the quantity passes it in an airway of an area, Pa.
/// Throws bw::InputError when the hole is not smaller than the airway.
double pressure(double opening, double airway_area, double quantity, double density = 1.2);

/// The opening, m^2, that drops the pressure at the quantity in an airway of the area. A
/// pressure of zero or less needs no regulator and gives the whole airway.
double opening(double pressure, double airway_area, double quantity, double density = 1.2);

/// The opening as a resistance would give it: the hole that adds this resistance to an airway.
double opening_for_resistance(double resistance, double airway_area, double density = 1.2);

}  // namespace bw::regulator
