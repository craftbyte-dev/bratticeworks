#pragma once

#include <vector>

/// Psychrometry of mine air: the state of the air in an airway from a barometer and a whirling or
/// aspirated hygrometer, and the density that the pressure drops and fan duties depend on.
///
/// Temperatures are in degrees Celsius, pressures in pascals and moisture contents in kilograms of
/// water vapour per kilogram of dry air.
namespace bw::air {

/// Saturation vapour pressure over water at a temperature, by the Magnus form used in mine
/// ventilation texts. Good to a fraction of a percent from -20 to 60 degrees.
double saturation_pressure(double celsius);

/// The temperature at which air of this vapour pressure would be saturated.
double dew_point(double vapour_pressure);

/// The psychrometer constant, per kelvin, for a well ventilated wet bulb.
inline constexpr double psychrometer_constant = 0.000644;

/// The state of a sample of air.
struct State {
    double pressure = 0;           ///< barometric pressure, Pa
    double dry_bulb = 0;           ///< degrees C
    double wet_bulb = 0;           ///< degrees C
    double vapour_pressure = 0;    ///< Pa
    double relative_humidity = 0;  ///< 0 to 1
    double moisture_content = 0;   ///< kg vapour per kg dry air
    double density = 0;            ///< kg/m^3 of moist air
    double enthalpy = 0;           ///< J per kg of dry air
    double dew_point = 0;          ///< degrees C
};

/// The state from a barometer reading and wet and dry bulb temperatures. Throws bw::InputError
/// when the wet bulb reads above the dry bulb or the pressure is not positive.
State from_psychrometer(double pressure, double dry_bulb, double wet_bulb);

/// The state from a barometer reading, a dry bulb temperature and a relative humidity between 0
/// and 1. The wet bulb is found by solving the psychrometer equation.
State from_humidity(double pressure, double dry_bulb, double relative_humidity);

/// One airstream arriving at a junction: its quantity and the state of its air.
struct Stream {
    double quantity = 0;  ///< m^3/s
    State state;
};

/// The air leaving a junction where streams meet and mix: their dry air, moisture and enthalpy
/// add by mass, and the mixture is at the first stream's pressure. The dry bulb is found from
/// the mixed enthalpy and moisture content, and the wet bulb from those. Throws bw::InputError
/// for no streams or a stream with no air.
State mix(const std::vector<Stream>& streams);

/// The dry bulb of air of a moisture content and specific enthalpy.
double dry_bulb_from(double enthalpy, double moisture_content);

/// The density of moist air, kg/m^3.
double density(double pressure, double dry_bulb, double vapour_pressure);

/// The density of dry air, kg/m^3.
double dry_density(double pressure, double dry_bulb);

/// Kilograms of vapour per kilogram of dry air.
double moisture_content(double pressure, double vapour_pressure);

/// Specific enthalpy in joules per kilogram of dry air, taking zero at 0 degrees and dry.
double enthalpy(double dry_bulb, double moisture_content);

}  // namespace bw::air
