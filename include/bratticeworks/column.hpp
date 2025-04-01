#pragma once

/// The air in a shaft: how its pressure and temperature change with depth, and the mean density
/// that natural ventilation and the network's airway densities come from.
///
/// Depths are positive downwards, in metres. Temperatures are in degrees Celsius and pressures in
/// pascals.
namespace bw::column {

/// Specific heat of dry air at constant pressure, J/(kg K).
inline constexpr double specific_heat = 1005.0;

/// How fast dry air warms as it falls without gaining or losing heat, about 9.8 K per kilometre.
double adiabatic_lapse();

/// The pressure at the foot of a column of air at a constant mean temperature, by the
/// barometric formula.
double pressure_at_depth(double top_pressure, double depth, double mean_temperature);

/// The air at the top and foot of a shaft and the mean density between them.
struct Column {
    double depth = 0;
    double top_pressure = 0;
    double bottom_pressure = 0;
    double top_temperature = 0;
    double bottom_temperature = 0;
    double mean_density = 0;  ///< kg/m^3, the weight of the column over its height
};

/// A downcast that compresses its air without heat passing to or from the walls: the air warms
/// at the adiabatic lapse rate and the pressure follows the polytropic law.
Column adiabatic(double top_pressure, double top_temperature, double depth);

/// A shaft where the temperature at the foot is known, from a reading or because the walls have
/// set it. The temperature is taken to change evenly with depth.
Column measured(double top_pressure, double top_temperature, double bottom_temperature,
                double depth);

/// The natural ventilation pressure between a downcast and an upcast reaching the same depth from
/// collars at the same level: gravity on the heavier column less gravity on the lighter, Pa.
/// Throws bw::InputError when the two columns are not the same depth.
double natural_pressure(const Column& downcast, const Column& upcast);

/// The virgin rock temperature at a depth below the surface, from the rock temperature just
/// below the surface and a geothermal gradient in K per 100 m.
double rock_temperature(double surface_rock, double gradient_per_100m, double depth);

}  // namespace bw::column
