#include "bratticeworks/units.hpp"

#include "bratticeworks/text.hpp"

namespace bw::units {

namespace {

constexpr double cubic_feet = metres_per_foot * metres_per_foot * metres_per_foot;
constexpr double kcfm = 1000.0 * cubic_feet / 60.0;
constexpr double pounds_force = kilograms_per_pound * 9.80665;

}  // namespace

double cubic_metres_per_second(double cfm) {
    return cfm * cubic_feet / 60.0;
}

double cubic_feet_per_minute(double m3s) {
    return m3s * 60.0 / cubic_feet;
}

double pascals_from_inches(double inches) {
    return inches * pascals_per_inch_of_water;
}

double inches_of_water(double pascals) {
    return pascals / pascals_per_inch_of_water;
}

double metres(double ft) {
    return ft * metres_per_foot;
}

double feet(double m) {
    return m / metres_per_foot;
}

double square_metres(double sq_ft) {
    return sq_ft * metres_per_foot * metres_per_foot;
}

double square_feet(double sq_m) {
    return sq_m / (metres_per_foot * metres_per_foot);
}

double metres_per_second(double fpm) {
    return fpm * metres_per_foot / 60.0;
}

double feet_per_minute(double ms) {
    return ms * 60.0 / metres_per_foot;
}

double kilograms_per_cubic_metre(double lb_per_ft3) {
    return lb_per_ft3 * kilograms_per_pound / cubic_feet;
}

double pounds_per_cubic_foot(double kg_per_m3) {
    return kg_per_m3 * cubic_feet / kilograms_per_pound;
}

double resistance_si(double pu) {
    // p = R Q^2 with p in inches of water and Q in thousands of cfm.
    return pu * pascals_per_inch_of_water / (kcfm * kcfm);
}

double practical_units(double ns2_per_m8) {
    return ns2_per_m8 * (kcfm * kcfm) / pascals_per_inch_of_water;
}

double friction_factor_si(double imperial_e10) {
    // p = k S Q^2 / A^3 with p in lbf/ft^2, S and A in feet and Q in ft^3/min. Converting each
    // quantity leaves a factor of lbf/ft^2 times ft^4 over (ft^3/min)^2.
    double lbf_per_ft2 = pounds_force / (metres_per_foot * metres_per_foot);
    double ft4 = metres_per_foot * metres_per_foot * metres_per_foot * metres_per_foot;
    double per_minute = cubic_feet / 60.0;
    return imperial_e10 * 1e-10 * lbf_per_ft2 * ft4 / (per_minute * per_minute);
}

double friction_factor_imperial(double kg_per_m3) {
    return kg_per_m3 / friction_factor_si(1.0);
}

double kilowatts(double hp) {
    return hp * 0.745699872;
}

double horsepower(double kw) {
    return kw / 0.745699872;
}

double celsius(double f) {
    return (f - 32.0) * 5.0 / 9.0;
}

double fahrenheit(double c) {
    return c * 9.0 / 5.0 + 32.0;
}

std::optional<System> parse_system(std::string_view s) {
    if (text::iequals(s, "metric") || text::iequals(s, "si")) {
        return System::metric;
    }
    if (text::iequals(s, "imperial")) {
        return System::imperial;
    }
    return std::nullopt;
}

}  // namespace bw::units
