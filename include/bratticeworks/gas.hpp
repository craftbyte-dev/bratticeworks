#pragma once

#include <span>

/// The air a place needs to keep its gases and fumes down: methane from the strata, exhaust from
/// diesel engines and the fumes of a blast. Concentrations are fractions, not percentages, and
/// quantities are in m^3/s.
namespace bw::gas {

/// The concentration of a gas once an emission mixes with the air brought to it.
double concentration(double emission, double air, double intake = 0);

/// The air that keeps an emission at or below a limit, given what the intake air already holds.
/// Throws bw::InputError when the intake is already at the limit.
double dilution_quantity(double emission, double limit, double intake = 0);

/// The buoyancy of methane against air, (rho_air - rho_methane) / rho_air.
inline constexpr double methane_buoyancy = 0.445;

/// The layering number of Bakke and Leach for methane feeding into the roof of an airway: the
/// air velocity over the cube root of the buoyancy flux per metre of width. Below about 2.5 the
/// gas lies in a layer along the roof; above 5 it is mixed away.
double layering_number(double velocity, double emission, double width);

/// The velocity that gives a layering number.
double layering_velocity(double layering, double emission, double width);

/// How a fleet's engines add up for dilution.
enum class Fleet {
    sum,       ///< every engine counted at its full rating
    weighted,  ///< the largest at 100 percent, the next at 75 and the rest at 50
};

/// The air for diesel engines of the given ratings in kW, at so much air per kW.
double diesel_quantity(std::span<const double> ratings, double per_kw = 0.06,
                       Fleet rule = Fleet::sum);

/// The concentration of fumes in a heading of a volume swept by a quantity, perfectly mixed,
/// after a number of seconds.
double fumes_after(double start, double volume, double quantity, double seconds);

/// The seconds until the fumes in a heading fall from one concentration to another. Throws
/// bw::InputError for a target above the start or a quantity that is not positive.
double clearance_time(double start, double target, double volume, double quantity);

}  // namespace bw::gas
