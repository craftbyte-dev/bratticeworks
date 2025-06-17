#include "bratticeworks/calibrate.hpp"

#include "bratticeworks/units.hpp"

namespace bw {

Calibration calibrate(const Network& network, const Survey& survey) {
    Calibration out;
    out.network = network;
    auto reduced = reduce(survey);
    for (const auto& r : reduced) {
        const auto& leg = survey.legs[r.leg];
        auto b = network.find_branch(leg.airway);
        bool matched = false;
        if (b) {
            const auto& br = network.branch(*b);
            const auto& from = network.junction(br.from).name;
            const auto& to = network.junction(br.to).name;
            matched = (from == leg.from && to == leg.to) || (from == leg.to && to == leg.from);
        }
        if (!matched || network.branch(*b).fan) {
            out.unmatched.push_back(r.leg);
            continue;
        }
        double after = r.standard_resistance * network.density_in(*b) / units::standard_density;
        out.changed.push_back({*b, r.leg, network.branch(*b).resistance, after});
        out.network.branch(*b).resistance = after;
    }
    return out;
}

}  // namespace bw
