#pragma once

#include <span>

/// Measuring the quantity in an airway: an anemometer swept across the section, a cloud of smoke
/// timed along it, or a pitot-static tube.
namespace bw::traverse {

/// An anemometer's calibration from its certificate: true velocity = offset + slope x reading.
struct Calibration {
    double offset = 0;
    double slope = 1;
};

/// The true velocity an anemometer reading stands for.
double calibrated(double reading, const Calibration& c);

/// A moving traverse with the observer in the airway reads high, since the air speeds up to
/// pass the observer's body. Scales the reading by (A - body) / A. Throws bw::InputError when
/// the body would fill the airway.
double observer_corrected(double velocity, double airway_area, double body_area = 0.4);

/// The mean of the readings at the points of a fixed point traverse. Throws bw::InputError for
/// no readings.
double fixed_point_mean(std::span<const double> readings);

/// The centre line velocity of a smoke cloud timed over a distance, turned into the mean
/// velocity across the airway by the usual factor of 0.8.
double smoke(double distance, double seconds, double factor = 0.8);

/// The velocity from a pitot-static tube's velocity pressure, Pa.
double pitot(double velocity_pressure, double density = 1.2);

}  // namespace bw::traverse
