#include "bratticeworks/solver.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"

namespace bw {

namespace {

/// The pressure a branch's fan adds at a quantity, and its slope.
std::pair<double, double> fan_at(const Network& n, const Branch& b, double q) {
    if (!b.fan) {
        return {0.0, 0.0};
    }
    const auto& curve = n.fan(*b.fan).curve;
    return {curve.pressure(q), curve.slope(q)};
}

/// Where a mesh closed by a fan should start: halfway between the stall point and the end of
/// the curve, safely on the stable side.
double fan_start(const Network& n, const Branch& b) {
    const auto& curve = n.fan(*b.fan).curve;
    return 0.5 * (curve.stall_quantity() + curve.max_quantity());
}

}  // namespace

double natural_ventilation(const Network& network, const Mesh& mesh) {
    double total = 0;
    for (const auto& mb : mesh.branches) {
        total += mb.sign * network.natural_pressure(mb.branch);
    }
    return total;
}

double regulator_resistance(double pressure, double quantity) {
    if (!(pressure > 0) || quantity == 0) {
        return 0;
    }
    return pressure / (quantity * quantity);
}

Solution solve(const Network& network, const SolveOptions& options) {
    const auto& branches = network.branches();
    std::vector<TreeRole> roles(branches.size(), TreeRole::any);
    for (std::size_t i = 0; i < branches.size(); ++i) {
        if (branches[i].fixed_quantity) {
            roles[i] = TreeRole::must_chord;
        } else if (branches[i].fan) {
            roles[i] = TreeRole::prefer_chord;
        }
    }

    Solution s;
    s.meshes = fundamental_meshes(network, roles);
    s.natural_pressure.resize(branches.size());
    for (std::size_t i = 0; i < branches.size(); ++i) {
        s.natural_pressure[i] = network.natural_pressure(i);
    }
    s.quantity.assign(branches.size(), 0.0);

    // Every branch flow is the sum of the flows of the meshes through it, so starting each mesh
    // at a flow keeps continuity at the junctions throughout.
    for (const auto& m : s.meshes) {
        const auto& chord = branches[m.chord];
        double start = chord.fixed_quantity ? *chord.fixed_quantity
                       : chord.fan          ? fan_start(network, chord)
                                            : 1.0;
        for (const auto& mb : m.branches) {
            s.quantity[mb.branch] += mb.sign * start;
        }
    }

    for (s.iterations = 1; s.iterations <= options.max_iterations; ++s.iterations) {
        double largest = 0;
        for (const auto& m : s.meshes) {
            if (branches[m.chord].fixed_quantity) {
                continue;
            }
            double residual = 0;
            double slope = 0;
            for (const auto& mb : m.branches) {
                const auto& b = branches[mb.branch];
                double q = s.quantity[mb.branch];
                auto [fp, fs] = fan_at(network, b, q);
                residual +=
                    mb.sign * (b.resistance * q * std::abs(q) - fp - s.natural_pressure[mb.branch]);
                slope += 2.0 * b.resistance * std::abs(q) - fs;
            }
            if (!(slope > 0)) {
                // A mesh with no resistance carrying any flow, or a fan pushed into stall; a
                // small step keeps the iteration moving without leaping across the curve.
                slope = std::max(1e-3, std::abs(residual));
            }
            double dq = -residual / slope;
            for (const auto& mb : m.branches) {
                s.quantity[mb.branch] += mb.sign * dq;
            }
            largest = std::max(largest, std::abs(dq));
        }
        s.last_correction = largest;
        if (!std::isfinite(largest)) {
            throw NetworkError(
                "the air distribution diverged; check the fan curves and resistances");
        }
        if (largest < options.tolerance) {
            break;
        }
    }
    if (s.iterations > options.max_iterations) {
        throw NetworkError(std::format(
            "the air distribution did not settle in {} iterations; the last correction was {:.3g} "
            "m3/s",
            options.max_iterations, s.last_correction));
    }

    s.pressure_drop.resize(branches.size());
    s.fan_pressure.resize(branches.size());
    s.regulator_pressure.assign(branches.size(), 0.0);
    for (std::size_t i = 0; i < branches.size(); ++i) {
        double q = s.quantity[i];
        s.pressure_drop[i] = branches[i].resistance * q * std::abs(q);
        s.fan_pressure[i] = fan_at(network, branches[i], q).first;
    }
    for (const auto& m : s.meshes) {
        if (!branches[m.chord].fixed_quantity) {
            continue;
        }
        // The regulator takes up whatever the rest of the mesh leaves unbalanced.
        double residual = 0;
        for (const auto& mb : m.branches) {
            residual += mb.sign * (s.pressure_drop[mb.branch] - s.fan_pressure[mb.branch] -
                                   s.natural_pressure[mb.branch]);
        }
        s.regulator_pressure[m.chord] = -residual;
    }
    return s;
}

}  // namespace bw
