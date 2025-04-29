#include "bratticeworks/duct.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/numeric.hpp"

namespace bw::duct {

namespace {

void check(const Duct& d) {
    auto positive = [](double v, const char* what) {
        if (!(v > 0) || !std::isfinite(v)) {
            throw InputError(std::format("a duct's {} must be positive, not {}", what, v));
        }
    };
    positive(d.length, "length");
    positive(d.diameter, "diameter");
    positive(d.friction_factor, "friction factor");
    positive(d.joint_spacing, "joint spacing");
    positive(d.density, "air density");
    if (!(d.leakage >= 0)) {
        throw InputError(std::format("a duct cannot leak {} m3/s", d.leakage));
    }
}

double area(const Duct& d) {
    return airway::circular(d.diameter).area;
}

}  // namespace

double resistance(const Duct& d) {
    check(d);
    return airway::resistance(d.friction_factor, d.length, airway::circular(d.diameter), d.density);
}

Duty for_face(const Duct& d, double face_quantity) {
    check(d);
    if (!(face_quantity > 0)) {
        throw InputError(std::format("the face needs a positive quantity, not {}", face_quantity));
    }
    // The pieces between joints, the last one short when the length is not a whole number of
    // spacings.
    auto joints = static_cast<int>(std::ceil(d.length / d.joint_spacing - 1e-9));
    double per_metre = resistance(d) / d.length;
    // A joint leaks q at 1000 Pa, so its own resistance is 1000 / q^2.
    double leak_at_1000 = d.leakage * d.joint_spacing / 100.0;

    // Start at the outlet, where the air leaves with its velocity pressure.
    double v = face_quantity / area(d);
    double q = face_quantity;
    double p = 0.5 * d.density * v * v;
    std::vector<Station> back;
    back.push_back({d.length, q, p});
    double at = d.length;
    for (int j = 0; j < joints; ++j) {
        double piece = std::min(d.joint_spacing, at);
        at -= piece;
        // Climb the piece towards the fan, then add what the joint at its fan end lets out.
        p += per_metre * piece * q * q;
        if (leak_at_1000 > 0 && at > 0) {
            q += leak_at_1000 * std::sqrt(p / 1000.0);
        }
        back.push_back({std::max(at, 0.0), q, p});
    }
    Duty out;
    out.face_quantity = face_quantity;
    out.fan_quantity = q;
    out.fan_pressure = p;
    out.stations.assign(back.rbegin(), back.rend());
    return out;
}

Duty with_fan(const Duct& d, const FanCurve& fan) {
    check(d);
    // More air at the face needs more pressure from the fan, so find where the two meet.
    auto excess = [&](double face) {
        auto duty = for_face(d, face);
        return fan.pressure(duty.fan_quantity) - duty.fan_pressure;
    };
    double lo = 1e-6;
    double hi = fan.max_quantity() * 2.0;
    if (excess(lo) < 0) {
        throw InputError("the fan cannot push air down the duct at all");
    }
    auto face = numeric::bisect(excess, lo, hi, 1e-9);
    if (!face) {
        throw InputError("the duct is so free the fan runs off the end of its curve");
    }
    auto duty = for_face(d, *face);
    if (duty.fan_quantity < fan.stall_quantity()) {
        throw InputError(
            std::format("the fan would be stalled at {:.2f} m3/s pushing down this "
                        "duct",
                        duty.fan_quantity));
    }
    return duty;
}

}  // namespace bw::duct
