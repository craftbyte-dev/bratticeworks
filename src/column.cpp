#include "bratticeworks/column.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/units.hpp"

namespace bw::column {

namespace {

constexpr double gas = units::dry_air_gas_constant;

double kelvin(double celsius) {
    double k = celsius + units::kelvin_offset;
    if (!(k > 0)) {
        throw InputError(std::format("{} C is below absolute zero", celsius));
    }
    return k;
}

void check(double top_pressure, double depth) {
    if (!(top_pressure > 0)) {
        throw InputError(
            std::format("the pressure at the top must be positive, not {}", top_pressure));
    }
    if (!(depth > 0) || !std::isfinite(depth)) {
        throw InputError(std::format("a shaft's depth must be positive, not {}", depth));
    }
}

double mean_density(double top, double bottom, double depth) {
    return (bottom - top) / (units::gravity * depth);
}

}  // namespace

double adiabatic_lapse() {
    return units::gravity / specific_heat;
}

double pressure_at_depth(double top_pressure, double depth, double mean_temperature) {
    check(top_pressure, depth);
    return top_pressure * std::exp(units::gravity * depth / (gas * kelvin(mean_temperature)));
}

Column adiabatic(double top_pressure, double top_temperature, double depth) {
    return measured(top_pressure, top_temperature, top_temperature + adiabatic_lapse() * depth,
                    depth);
}

Column measured(double top_pressure, double top_temperature, double bottom_temperature,
                double depth) {
    check(top_pressure, depth);
    double t0 = kelvin(top_temperature);
    double t1 = kelvin(bottom_temperature);
    Column c;
    c.depth = depth;
    c.top_pressure = top_pressure;
    c.top_temperature = top_temperature;
    c.bottom_temperature = bottom_temperature;
    // dp/dz = g p / (R T) with T linear in z integrates to a power of the temperature ratio, or
    // to the barometric formula when the temperature does not change.
    if (std::abs(t1 - t0) < 1e-9) {
        c.bottom_pressure = top_pressure * std::exp(units::gravity * depth / (gas * t0));
    } else {
        double lapse = (t1 - t0) / depth;
        c.bottom_pressure = top_pressure * std::pow(t1 / t0, units::gravity / (gas * lapse));
    }
    c.mean_density = mean_density(c.top_pressure, c.bottom_pressure, depth);
    return c;
}

double natural_pressure(const Column& downcast, const Column& upcast) {
    if (std::abs(downcast.depth - upcast.depth) > 1e-6) {
        throw InputError(
            std::format("the downcast is {} m deep and the upcast {} m; compare "
                        "shafts that reach the same level",
                        downcast.depth, upcast.depth));
    }
    // Both columns stand on the same height, so the difference at the foot is all gravity.
    return (downcast.bottom_pressure - downcast.top_pressure) -
           (upcast.bottom_pressure - upcast.top_pressure);
}

double rock_temperature(double surface_rock, double gradient_per_100m, double depth) {
    if (!(depth >= 0)) {
        throw InputError(std::format("a depth below the surface cannot be {}", depth));
    }
    return surface_rock + gradient_per_100m * depth / 100.0;
}

}  // namespace bw::column
