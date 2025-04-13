#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bratticeworks/airway.hpp"

/// Ventilation surveys: the pressure drops and quantities measured underground, reduced to the
/// resistances and friction factors a network model is built from.
namespace bw {

/// One leg of a pressure survey: an airway between two stations with what was measured on it.
struct SurveyLeg {
    std::string airway;
    std::string from;
    std::string to;
    int line = 0;                ///< where the leg was read, for messages
    double frictional_drop = 0;  ///< Pa, from the gauge or reduced from barometer readings
    double quantity = 0;         ///< m^3/s
    std::optional<double> length;
    std::optional<airway::Section> section;
    std::optional<double> density;  ///< kg/m^3 of the air in the leg, when measured
};

/// A pressure survey.
struct Survey {
    std::string name;
    std::string date;
    double density = 1.2;  ///< taken for any leg that gives no density of its own

    /// The density of the air in a leg.
    double density_of(const SurveyLeg& leg) const { return leg.density.value_or(density); }
    std::vector<SurveyLeg> legs;
};

/// What a leg reduces to.
struct LegReduction {
    std::size_t leg = 0;
    double resistance = 0;                  ///< N s^2/m^8 at the density it was measured in
    double standard_resistance = 0;         ///< the same at 1.2 kg/m^3, for comparing surveys
    std::optional<double> friction_factor;  ///< kg/m^3 at 1.2, when length and section are known
    std::optional<double> velocity;         ///< m/s, when the section is known
};

/// Reduces each leg: R = p / Q^2, scaled to standard density, and the friction factor of the
/// Atkinson equation where the leg's length and section were measured. Throws bw::InputError
/// for a leg that carried no air, which no resistance can be found from.
std::vector<LegReduction> reduce(const Survey& survey);

/// Reads a survey sheet. `[survey]` holds `name`, `date` and `density`. `[legs]` lists one leg a
/// line as the airway, the station it starts at and the station it ends at, then:
///
///     drop=125         the frictional pressure drop the gauge read, Pa
///     quantity=42.5    the quantity, m^3/s
///     l=450            the length of the leg, m
///     section="..."    its cross section
///     density=1.16     the density of the air in the leg
///
/// Throws bw::InputError naming the line at fault.
Survey read_survey(std::string_view text);

}  // namespace bw
