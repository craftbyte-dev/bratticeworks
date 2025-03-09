#pragma once

#include <optional>
#include <span>
#include <string>
#include <string_view>

/// Airway cross sections, linings and the Atkinson equation that turns them into a resistance.
///
/// The square law p = R Q^2 holds in every mine airway once the flow is fully turbulent, and
/// R = k L per / A^3 scaled by the air density over the 1.2 kg/m^3 the friction factor k is quoted
/// at. Lengths are in metres, areas in square metres and k in kilograms per cubic metre.
namespace bw::airway {

/// The size of an airway: its free area and the perimeter the air rubs against.
struct Section {
    double area = 0;       ///< m^2
    double perimeter = 0;  ///< m
};

/// A rectangular drive or heading.
Section rectangular(double width, double height);

/// A drive with vertical walls and a semicircular roof, as most arched roadways are driven.
/// The height is to the crown.
Section arched(double width, double height);

/// A circular shaft or raise.
Section circular(double diameter);

/// A section read from text: "rect 5.0x4.2", "arch 5.5x4.0", "circle 6.1", or "area 18.5 per
/// 17.2" when the section was surveyed rather than driven to a shape. Throws bw::InputError.
Section parse_section(std::string_view text);

/// A lining or kind of airway with the friction factor usually taken for it.
struct Lining {
    std::string_view name;
    double friction_factor;  ///< kg/m^3 at 1.2 kg/m^3
    std::string_view description;
};

/// The table of typical friction factors, from the smoothest lining to the roughest.
std::span<const Lining> linings();

/// The friction factor for a lining named in the table, any case.
std::optional<double> lining_friction_factor(std::string_view name);

/// The Atkinson resistance, N s^2/m^8, of an airway at a density.
double resistance(double friction_factor, double length, const Section& section,
                  double density = 1.2);

/// The friction factor, at standard density, that a measured resistance implies.
double friction_factor(double resistance, double length, const Section& section,
                       double density = 1.2);

/// The frictional pressure drop of a quantity through a resistance, signed with the flow.
double pressure_drop(double resistance, double quantity);

/// The quantity a pressure drop drives through a resistance, signed with the drop.
double quantity(double resistance, double pressure_drop);

/// The mean velocity of a quantity through a section, m/s.
double velocity(double quantity, const Section& section);

/// The resistance of airways in series is the sum of theirs.
double series(std::span<const double> resistances);

/// The resistance of airways in parallel: 1/sqrt(R) adds.
double parallel(std::span<const double> resistances);

}  // namespace bw::airway
