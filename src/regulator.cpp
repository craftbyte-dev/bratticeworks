#include "bratticeworks/regulator.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"

namespace bw::regulator {

namespace {

void check_area(double a, const char* what) {
    if (!(a > 0) || !std::isfinite(a)) {
        throw InputError(std::format("{} must be positive, not {}", what, a));
    }
}

}  // namespace

double pressure(double opening_area, double airway_area, double quantity, double density) {
    check_area(opening_area, "a regulator opening");
    check_area(airway_area, "an airway area");
    if (opening_area >= airway_area) {
        throw InputError(std::format("an opening of {} m2 is no smaller than the {} m2 airway",
                                     opening_area, airway_area));
    }
    // The jet at the vena contracta against the air spread back across the airway.
    double jet = quantity / (contraction * opening_area);
    double spread = quantity / airway_area;
    double lost = jet - spread;
    return 0.5 * density * lost * lost;
}

double opening(double drop, double airway_area, double quantity, double density) {
    check_area(airway_area, "an airway area");
    if (!(drop > 0) || quantity == 0) {
        return airway_area;
    }
    double q = std::abs(quantity);
    // Q / (Cc A0) = Q / A + sqrt(2 p / rho)
    return q / (contraction * (q / airway_area + std::sqrt(2.0 * drop / density)));
}

double opening_for_resistance(double resistance, double airway_area, double density) {
    check_area(airway_area, "an airway area");
    if (!(resistance > 0)) {
        return airway_area;
    }
    // With p = R Q^2 the quantity cancels.
    return 1.0 / (contraction * (1.0 / airway_area + std::sqrt(2.0 * resistance / density)));
}

}  // namespace bw::regulator
