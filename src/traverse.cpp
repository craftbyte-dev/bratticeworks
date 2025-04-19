#include "bratticeworks/traverse.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"

namespace bw::traverse {

double calibrated(double reading, const Calibration& c) {
    return c.offset + c.slope * reading;
}

double observer_corrected(double velocity, double airway_area, double body_area) {
    if (!(airway_area > body_area) || !(body_area >= 0)) {
        throw InputError(std::format("an observer of {} m2 cannot traverse an airway of {} m2",
                                     body_area, airway_area));
    }
    return velocity * (airway_area - body_area) / airway_area;
}

double fixed_point_mean(std::span<const double> readings) {
    if (readings.empty()) {
        throw InputError("a traverse needs at least one reading");
    }
    double total = 0;
    for (double r : readings) {
        total += r;
    }
    return total / static_cast<double>(readings.size());
}

double smoke(double distance, double seconds, double factor) {
    if (!(distance > 0) || !(seconds > 0)) {
        throw InputError(
            std::format("a smoke timing needs a positive distance and time, not {} m in {} s",
                        distance, seconds));
    }
    return factor * distance / seconds;
}

double pitot(double velocity_pressure, double density) {
    if (!(velocity_pressure >= 0) || !(density > 0)) {
        throw InputError(
            std::format("a velocity pressure of {} Pa cannot be read", velocity_pressure));
    }
    return std::sqrt(2.0 * velocity_pressure / density);
}

}  // namespace bw::traverse
