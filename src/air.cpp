#include "bratticeworks/air.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/units.hpp"

namespace bw::air {

namespace {

constexpr double magnus_a = 610.6;
constexpr double magnus_b = 17.27;
constexpr double magnus_c = 237.3;

/// Ratio of the gas constants of dry air and vapour.
constexpr double epsilon = units::dry_air_gas_constant / units::vapour_gas_constant;

void check_pressure(double pressure) {
    if (!(pressure > 0) || !std::isfinite(pressure)) {
        throw InputError(std::format("barometric pressure must be positive, not {}", pressure));
    }
}

State fill(double pressure, double dry, double wet, double e) {
    State s;
    s.pressure = pressure;
    s.dry_bulb = dry;
    s.wet_bulb = wet;
    s.vapour_pressure = e;
    s.relative_humidity = e / saturation_pressure(dry);
    s.moisture_content = moisture_content(pressure, e);
    s.density = density(pressure, dry, e);
    s.enthalpy = enthalpy(dry, s.moisture_content);
    s.dew_point = e > 0 ? dew_point(e) : -273.15;
    return s;
}

}  // namespace

double saturation_pressure(double celsius) {
    return magnus_a * std::exp(magnus_b * celsius / (magnus_c + celsius));
}

double dew_point(double vapour_pressure) {
    double g = std::log(vapour_pressure / magnus_a);
    return magnus_c * g / (magnus_b - g);
}

double density(double pressure, double dry_bulb, double vapour_pressure) {
    // The vapour displaces dry air in proportion to 1 - epsilon of its partial pressure.
    double kelvin = dry_bulb + units::kelvin_offset;
    return (pressure - (1.0 - epsilon) * vapour_pressure) / (units::dry_air_gas_constant * kelvin);
}

double dry_density(double pressure, double dry_bulb) {
    return density(pressure, dry_bulb, 0.0);
}

double moisture_content(double pressure, double vapour_pressure) {
    return epsilon * vapour_pressure / (pressure - vapour_pressure);
}

double enthalpy(double dry_bulb, double moisture_content) {
    return 1005.0 * dry_bulb + moisture_content * (2501000.0 + 1880.0 * dry_bulb);
}

double dry_bulb_from(double h, double x) {
    // h = 1005 t + x (2501000 + 1880 t), solved for t.
    return (h - x * 2501000.0) / (1005.0 + 1880.0 * x);
}

State mix(const std::vector<Stream>& streams) {
    if (streams.empty()) {
        throw InputError("there are no airstreams to mix");
    }
    double dry_mass = 0;
    double water = 0;
    double heat = 0;
    for (const auto& s : streams) {
        if (!(s.quantity > 0)) {
            throw InputError(std::format("an airstream of {} m3/s brings no air", s.quantity));
        }
        // The mass of dry air in the stream: its density shared out by the moisture it carries.
        double m = s.quantity * s.state.density / (1.0 + s.state.moisture_content);
        dry_mass += m;
        water += m * s.state.moisture_content;
        heat += m * s.state.enthalpy;
    }
    double x = water / dry_mass;
    double h = heat / dry_mass;
    double p = streams.front().state.pressure;
    double t = dry_bulb_from(h, x);
    double e = x * p / (epsilon + x);
    double saturated = saturation_pressure(t);
    if (e > saturated) {
        // Mixing two near saturated streams can supersaturate; the excess falls out as mist,
        // which this simple balance leaves in the air.
        e = saturated;
    }
    // The wet bulb that gives this vapour pressure, by bisection as in from_humidity.
    double lo = t - 60.0;
    double hi = t;
    for (int i = 0; i < 100; ++i) {
        double mid = 0.5 * (lo + hi);
        double got = saturation_pressure(mid) - psychrometer_constant * p * (t - mid);
        (got < e ? lo : hi) = mid;
    }
    return fill(p, t, 0.5 * (lo + hi), e);
}

State from_psychrometer(double pressure, double dry_bulb, double wet_bulb) {
    check_pressure(pressure);
    if (wet_bulb > dry_bulb) {
        throw InputError(std::format("wet bulb {} reads above dry bulb {}", wet_bulb, dry_bulb));
    }
    double e =
        saturation_pressure(wet_bulb) - psychrometer_constant * pressure * (dry_bulb - wet_bulb);
    if (e < 0) {
        throw InputError(std::format("wet bulb {} is too far below dry bulb {} for any humidity",
                                     wet_bulb, dry_bulb));
    }
    return fill(pressure, dry_bulb, wet_bulb, e);
}

State from_humidity(double pressure, double dry_bulb, double relative_humidity) {
    check_pressure(pressure);
    if (!(relative_humidity >= 0 && relative_humidity <= 1)) {
        throw InputError(
            std::format("relative humidity must be between 0 and 1, not {}", relative_humidity));
    }
    double e = relative_humidity * saturation_pressure(dry_bulb);
    // The vapour pressure the psychrometer equation gives rises with the wet bulb, so bisect.
    double lo = dry_bulb - 60.0;
    double hi = dry_bulb;
    for (int i = 0; i < 100; ++i) {
        double mid = 0.5 * (lo + hi);
        double got = saturation_pressure(mid) - psychrometer_constant * pressure * (dry_bulb - mid);
        (got < e ? lo : hi) = mid;
    }
    return fill(pressure, dry_bulb, 0.5 * (lo + hi), e);
}

}  // namespace bw::air
