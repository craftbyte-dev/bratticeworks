#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/traverse.hpp"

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

/// A station of a barometer survey: where the barometer and the hygrometer were read.
struct Station {
    std::string name;
    double elevation = 0;           ///< m
    double pressure = 0;            ///< Pa, as read
    std::optional<double> dry;      ///< dry bulb, C
    std::optional<double> wet;      ///< wet bulb, C
    std::optional<double> minutes;  ///< time of the reading, minutes after midnight
};

/// A reading of the base barometer left at the surface while the survey went round, which
/// shows how the weather moved the pressure during the day.
struct BaseReading {
    double minutes = 0;
    double pressure = 0;
};

/// A pressure survey.
struct Survey {
    std::string name;
    std::string date;
    double density = 1.2;              ///< taken for any leg that gives no density of its own
    traverse::Calibration anemometer;  ///< applied to every velocity= reading
    double observer = 0.4;  ///< body area, m^2, a moving traverse is corrected for; 0 for none
    std::vector<Station> stations;
    std::vector<BaseReading> base;

    /// A station by name, or nothing.
    const Station* station(std::string_view name) const;

    /// A station's pressure with the weather's drift since the first base reading taken out.
    double corrected_pressure(const Station& station) const;

    /// The density of the air at a station, from its wet and dry bulbs, or the survey's
    /// density when they were not read.
    double density_at(const Station& station) const;

    /// The frictional drop between two stations by the barometer: the difference of their
    /// corrected pressures plus the weight of the air between them.
    double barometer_drop(const Station& from, const Station& to) const;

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

/// How well the measured quantities balance where legs meet: what came in less what went out.
/// A balance within a few percent of the air passing is a good survey.
struct StationBalance {
    std::string station;
    double in = 0;   ///< m^3/s arriving
    double out = 0;  ///< m^3/s leaving
    double error() const { return in - out; }
    /// The error as a share of the air passing the station.
    double relative() const { return in + out > 0 ? 2.0 * error() / (in + out) : 0.0; }
};

/// The balance at every station where air was measured both arriving and leaving, in the order
/// the stations are first named. A leg's quantity counts at its from station as leaving and at its
/// to station as arriving, or the other way round when it is negative.
std::vector<StationBalance> balance(const Survey& survey);

/// Reads a survey sheet. `[survey]` holds `name`, `date`, `density`, `anemometer = OFFSET SLOPE`
/// from the instrument's certificate and `observer = AREA` for moving traverses. `[stations]` lists
/// the barometer stations as name, elevation, pressure in Pa and optionally dry bulb, wet bulb and
/// the time as HH:MM. `[base]` lists the base barometer as time and pressure. `[legs]` lists one
/// leg a line as the airway, the station it starts at and the station it ends at, then:
///
///     drop=125         the frictional pressure drop the gauge read, Pa; without it the drop is
///                      reduced from the barometer readings at the two stations
///     quantity=42.5    the quantity, m^3/s, or instead
///     velocity=2.1     the anemometer's mean reading over a moving traverse, m/s, which is
///                      calibrated, corrected for the observer and multiplied by the area
///     smoke=30/45      a smoke cloud timed over 30 m in 45 s
///     pitot=2.6        a pitot-static tube's velocity pressure, Pa
///     l=450            the length of the leg, m
///     section="..."    its cross section
///     density=1.16     the density of the air in the leg
///
/// Throws bw::InputError naming the line at fault.
Survey read_survey(std::string_view text);

}  // namespace bw
