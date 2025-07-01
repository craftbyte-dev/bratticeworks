#include "bratticeworks/summary.hpp"

#include <cmath>

#include "bratticeworks/results.hpp"

namespace bw {

NetworkSummary summarise(const Network& n, const Solution& s) {
    NetworkSummary out;
    out.airways = static_cast<int>(n.branches().size());
    out.junctions = static_cast<int>(n.junctions().size());
    out.fans = static_cast<int>(n.fans().size());
    for (std::size_t b = 0; b < n.branches().size(); ++b) {
        const auto& br = n.branch(b);
        double q = s.quantity[b];
        out.length += br.length;
        out.friction_power += air_power(std::abs(s.pressure_drop[b]), std::abs(q));
        if (br.fixed_quantity) {
            if (s.regulator_pressure[b] > 0) {
                ++out.regulators;
                out.regulator_power += air_power(s.regulator_pressure[b], std::abs(q));
            } else {
                ++out.boosters_needed;
            }
        }
        // Air comes in from the surface along airways leaving a surface junction, or arriving
        // at one against their direction.
        if (n.junction(br.from).surface && q > 0) {
            out.intake += q;
        }
        if (n.junction(br.to).surface && q < 0) {
            out.intake -= q;
        }
    }
    auto duties = fan_duties(n, s);
    double shaft = 0;
    bool every_power = !duties.empty();
    for (const auto& d : duties) {
        out.fan_air_power += d.air_power;
        if (d.shaft_power) {
            shaft += *d.shaft_power;
        } else {
            every_power = false;
        }
    }
    if (every_power) {
        out.fan_shaft_power = shaft;
    }
    if (duties.size() == 1 && duties[0].quantity > 0 && duties[0].pressure > 0) {
        out.mine_resistance = duties[0].system_resistance;
        out.equivalent_orifice = equivalent_orifice(*out.mine_resistance, n.density);
    }
    return out;
}

}  // namespace bw
