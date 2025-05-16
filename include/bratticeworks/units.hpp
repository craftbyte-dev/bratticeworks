#pragma once

#include <optional>
#include <string_view>

/// Physical constants and the conversions between the metric units bratticeworks computes in and
/// the imperial units still found on older mine plans and fan curves.
///
/// Everything inside the library is SI: pascals, cubic metres per second, metres, kilograms per
/// cubic metre and the Atkinson resistance in N s^2 / m^8. Conversions happen only where values are
/// read or printed.
namespace bw::units {

/// Gravitational acceleration used throughout, as in mine ventilation practice.
inline constexpr double gravity = 9.81;

/// The density friction factors and fan curves are quoted at unless stated otherwise.
inline constexpr double standard_density = 1.2;

/// Gas constant of dry air, J/(kg K).
inline constexpr double dry_air_gas_constant = 287.04;

/// Gas constant of water vapour, J/(kg K).
inline constexpr double vapour_gas_constant = 461.5;

/// Kelvin at zero degrees Celsius.
inline constexpr double kelvin_offset = 273.15;

inline constexpr double metres_per_foot = 0.3048;
inline constexpr double pascals_per_inch_of_water = 249.0889;
inline constexpr double pascals_per_psi = 6894.757;
inline constexpr double kilograms_per_pound = 0.45359237;

/// Cubic feet per minute to cubic metres per second.
double cubic_metres_per_second(double cfm);
double cubic_feet_per_minute(double m3s);

/// Inches of water gauge to pascals and back.
double pascals_from_inches(double inches_of_water);
double inches_of_water(double pascals);

/// Feet to metres and back.
double metres(double feet);
double feet(double metres);

/// Square feet to square metres and back.
double square_metres(double square_feet);
double square_feet(double square_metres);

/// Feet per minute to metres per second and back.
double metres_per_second(double feet_per_minute);
double feet_per_minute(double metres_per_second);

/// Pounds per cubic foot to kilograms per cubic metre and back.
double kilograms_per_cubic_metre(double pounds_per_cubic_foot);
double pounds_per_cubic_foot(double kg_per_m3);

/// Resistance in the American practical unit, inches of water per thousand cfm squared, to
/// N s^2 / m^8 and back.
double resistance_si(double practical_units);
double practical_units(double ns2_per_m8);

/// The imperial Atkinson friction factor, in units of 10^-10 lbf min^2 / ft^4 as the old tables
/// quote it, to kg/m^3 and back.
double friction_factor_si(double imperial_e10);
double friction_factor_imperial(double kg_per_m3);

/// Horsepower to kilowatts and back.
double kilowatts(double horsepower);
double horsepower(double kilowatts);

/// Degrees Fahrenheit to Celsius and back.
double celsius(double fahrenheit);
double fahrenheit(double celsius);

/// The unit system a file or a report uses.
enum class System { metric, imperial };

/// "metric" or "imperial", any case; "si" is taken as metric.
std::optional<System> parse_system(std::string_view s);

}  // namespace bw::units
