#include "bratticeworks/sensitivity.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/solver.hpp"

namespace bw {

std::vector<Influence> sensitivity(const Network& network, std::size_t target, double step) {
    if (target >= network.branches().size()) {
        throw InputError("the target is not an airway of the network");
    }
    if (!(step > 0) || step >= 1) {
        throw InputError(std::format("the step is a small fraction, not {}", step));
    }
    for (const auto& b : network.branches()) {
        if (b.fixed_quantity) {
            throw InputError(
                std::format("airway {} holds a fixed quantity; freeze it into its "
                            "regulator before asking what moves the air",
                            b.id));
        }
    }
    double base = solve(network).quantity[target];
    std::vector<Influence> out;
    for (std::size_t b = 0; b < network.branches().size(); ++b) {
        if (!(network.branch(b).resistance > 0)) {
            continue;
        }
        Network changed = network;
        changed.branch(b).resistance *= 1.0 + step;
        double q = solve(changed).quantity[target];
        Influence i;
        i.branch = b;
        i.change = q - base;
        i.elasticity = std::abs(base) > 1e-12 ? (q - base) / std::abs(base) / step : 0.0;
        out.push_back(i);
    }
    std::stable_sort(out.begin(), out.end(), [](const Influence& a, const Influence& b) {
        return std::abs(a.elasticity) > std::abs(b.elasticity);
    });
    return out;
}

}  // namespace bw
