#include "bratticeworks/results.hpp"

#include <cmath>

namespace bw {

namespace {

/// The coefficient of contraction of a sharp edged orifice.
constexpr double contraction = 0.65;

}  // namespace

std::vector<double> junction_pressures(const Network& network, const Solution& solution) {
    const auto& junctions = network.junctions();
    const auto& branches = network.branches();
    auto map = network.node_map();
    std::size_t nodes = network.node_count();

    // Spread out from the surface, or from the first junction when nothing reaches the surface.
    std::size_t start = 0;
    for (std::size_t j = 0; j < junctions.size(); ++j) {
        if (junctions[j].surface) {
            start = map[j];
            break;
        }
    }
    std::vector<std::vector<std::size_t>> touching(nodes);
    for (std::size_t b = 0; b < branches.size(); ++b) {
        touching[map[branches[b].from]].push_back(b);
        touching[map[branches[b].to]].push_back(b);
    }
    std::vector<double> at(nodes, 0.0);
    std::vector<bool> known(nodes, false);
    std::vector<std::size_t> queue;
    if (nodes > 0) {
        known[start] = true;
        queue.push_back(start);
    }
    for (std::size_t i = 0; i < queue.size(); ++i) {
        std::size_t u = queue[i];
        for (std::size_t b : touching[u]) {
            // Going along a branch the air loses its drop and its regulator, and gains its fan
            // and whatever gravity gives it against the outside air.
            double gain = solution.fan_pressure[b] + solution.natural_pressure[b] -
                          solution.pressure_drop[b] - solution.regulator_pressure[b];
            std::size_t from = map[branches[b].from];
            std::size_t to = map[branches[b].to];
            std::size_t v = from == u ? to : from;
            if (!known[v]) {
                at[v] = from == u ? at[u] + gain : at[u] - gain;
                known[v] = true;
                queue.push_back(v);
            }
        }
    }
    std::vector<double> out(junctions.size());
    for (std::size_t j = 0; j < junctions.size(); ++j) {
        out[j] = at[map[j]];
    }
    return out;
}

std::vector<FanDuty> fan_duties(const Network& network, const Solution& solution) {
    std::vector<FanDuty> out;
    for (std::size_t b = 0; b < network.branches().size(); ++b) {
        const auto& branch = network.branch(b);
        if (!branch.fan) {
            continue;
        }
        const auto& curve = network.fan(*branch.fan).curve;
        FanDuty d;
        d.fan = *branch.fan;
        d.branch = b;
        d.quantity = solution.quantity[b];
        d.pressure = solution.fan_pressure[b];
        d.air_power = air_power(d.pressure, d.quantity);
        d.shaft_power = curve.power(d.quantity);
        d.efficiency = curve.efficiency(d.quantity);
        d.system_resistance = d.quantity != 0 ? d.pressure / (d.quantity * d.quantity) : 0.0;
        d.stalled = d.quantity < curve.stall_quantity();
        d.off_curve = d.quantity < curve.min_quantity() || d.quantity > curve.max_quantity();
        out.push_back(d);
    }
    return out;
}

double air_power(double pressure, double quantity) {
    return pressure * quantity / 1000.0;
}

double equivalent_orifice(double resistance, double density) {
    // p = rho/2 (Q / (Cc A))^2 = R Q^2
    return std::sqrt(density / (2.0 * resistance)) / contraction;
}

std::optional<double> velocity(const Network& network, const Solution& solution,
                               std::size_t branch) {
    const auto& area = network.branch(branch).area;
    if (!area) {
        return std::nullopt;
    }
    return solution.quantity[branch] / *area;
}

}  // namespace bw
