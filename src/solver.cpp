#include "bratticeworks/solver.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <optional>
#include <utility>

#include "bratticeworks/error.hpp"
#include "bratticeworks/numeric.hpp"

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

/// The pressure a branch loses less what drives it, and how that changes with its quantity.
std::pair<double, double> head(const Network& n, const Solution& s, std::size_t branch) {
    const auto& b = n.branch(branch);
    double q = s.quantity[branch];
    auto [fp, fs] = fan_at(n, b, q);
    return {b.resistance * q * std::abs(q) - fp - s.natural_pressure[branch],
            2.0 * b.resistance * std::abs(q) - fs};
}

/// One pass of Hardy Cross: each free mesh corrected in turn. Returns the largest correction.
double hardy_cross_pass(const Network& network, Solution& s) {
    double largest = 0;
    for (const auto& m : s.meshes) {
        if (network.branch(m.chord).fixed_quantity) {
            continue;
        }
        double residual = 0;
        double slope = 0;
        for (const auto& mb : m.branches) {
            auto [h, dh] = head(network, s, mb.branch);
            residual += mb.sign * h;
            slope += dh;
        }
        if (!(slope > 0)) {
            // A mesh with no resistance carrying any flow, or a fan pushed into stall; a small
            // step keeps the iteration moving without leaping across the curve.
            slope = std::max(1e-3, std::abs(residual));
        }
        double dq = -residual / slope;
        for (const auto& mb : m.branches) {
            s.quantity[mb.branch] += mb.sign * dq;
        }
        largest = std::max(largest, std::abs(dq));
    }
    return largest;
}

/// One Newton pass over all the free meshes together. Returns the largest correction, or
/// nothing when the Jacobian is singular or not positive along its diagonal.
std::optional<double> newton_pass(const Network& network, Solution& s) {
    std::vector<std::size_t> free;
    std::vector<int> slot(s.meshes.size(), -1);
    for (std::size_t m = 0; m < s.meshes.size(); ++m) {
        if (!network.branch(s.meshes[m].chord).fixed_quantity) {
            slot[m] = static_cast<int>(free.size());
            free.push_back(m);
        }
    }
    if (free.empty()) {
        return 0.0;
    }
    // Which free meshes each branch belongs to, and which way round.
    std::vector<std::vector<std::pair<std::size_t, int>>> through(network.branches().size());
    for (std::size_t m : free) {
        for (const auto& mb : s.meshes[m].branches) {
            through[mb.branch].push_back({static_cast<std::size_t>(slot[m]), mb.sign});
        }
    }
    std::size_t k = free.size();
    std::vector<std::vector<double>> jacobian(k, std::vector<double>(k, 0.0));
    std::vector<double> residual(k, 0.0);
    for (std::size_t b = 0; b < through.size(); ++b) {
        if (through[b].empty()) {
            continue;
        }
        auto [h, dh] = head(network, s, b);
        for (const auto& [i, si] : through[b]) {
            residual[i] -= si * h;
            for (const auto& [j, sj] : through[b]) {
                jacobian[i][j] += si * sj * dh;
            }
        }
    }
    for (std::size_t i = 0; i < k; ++i) {
        if (!(jacobian[i][i] > 0)) {
            return std::nullopt;
        }
    }
    auto step = numeric::solve(std::move(jacobian), std::move(residual));
    if (!step) {
        return std::nullopt;
    }
    double largest = 0;
    for (std::size_t i = 0; i < k; ++i) {
        for (const auto& mb : s.meshes[free[i]].branches) {
            s.quantity[mb.branch] += mb.sign * (*step)[i];
        }
        largest = std::max(largest, std::abs((*step)[i]));
    }
    return largest;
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
        std::optional<double> step;
        if (options.method == Method::newton) {
            step = newton_pass(network, s);
        }
        // Hardy Cross when asked for, and whenever the Jacobian cannot be solved, as it cannot
        // while a fan sits on the rising side of its curve.
        double largest = step ? *step : hardy_cross_pass(network, s);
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
