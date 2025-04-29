#pragma once

#include <vector>

#include "bratticeworks/fan.hpp"

/// Auxiliary ventilation: a fan in the through-ventilated airway blowing air down a duct to a
/// blind heading. Ducts leak at every joint, so the fan has to pass more air than reaches the
/// face, and the more so the longer the duct and the higher its pressure.
namespace bw::duct {

/// A run of duct.
struct Duct {
    double length = 0;                ///< m from the fan to the outlet at the face
    double diameter = 0;              ///< m
    double friction_factor = 0.0037;  ///< kg/m^3; a well hung flexible duct
    double joint_spacing = 10.0;      ///< m between joints, where the leaks are
    /// m^3/s leaked by every 100 m of duct at 1000 Pa, as the makers quote it. Zero for a duct
    /// that does not leak.
    double leakage = 0.0;
    double density = 1.2;
};

/// One joint along the duct, counted from the fan.
struct Station {
    double distance = 0;  ///< m from the fan
    double quantity = 0;  ///< m^3/s in the duct just past the joint
    double pressure = 0;  ///< Pa in the duct above the airway outside
};

/// The duct's duty.
struct Duty {
    double fan_quantity = 0;   ///< m^3/s
    double fan_pressure = 0;   ///< Pa the fan has to give, outlet velocity pressure included
    double face_quantity = 0;  ///< m^3/s leaving the outlet
    std::vector<Station> stations;

    /// The share of the fan's air that reaches the face.
    double efficiency() const { return fan_quantity > 0 ? face_quantity / fan_quantity : 0; }
};

/// The resistance of the duct's wall friction over its whole length, N s^2/m^8.
double resistance(const Duct& d);

/// Marches back from the face to the fan for the duty that delivers a quantity at the face.
/// Throws bw::InputError for a duct that cannot be built as described.
Duty for_face(const Duct& d, double face_quantity);

/// The duty when a fan of a given curve drives the duct. Throws bw::InputError when the fan
/// cannot push air down the duct on the stable side of its curve.
Duty with_fan(const Duct& d, const FanCurve& fan);

}  // namespace bw::duct
