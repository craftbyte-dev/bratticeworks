#pragma once

#include <vector>

#include "bratticeworks/meshes.hpp"
#include "bratticeworks/network.hpp"

namespace bw {

/// How the mesh corrections are found.
enum class Method {
    /// Each mesh corrected in turn from its own residual and slope, as Hardy Cross did by hand.
    hardy_cross,
    /// Every mesh corrected at once from the full Jacobian of the mesh equations, which
    /// settles in a handful of passes where many meshes share airways.
    newton,
};

/// When to stop iterating, and how.
struct SolveOptions {
    double tolerance = 1e-6;    ///< stop once no mesh correction exceeds this, m^3/s
    int max_iterations = 5000;  ///< throw if the corrections have not settled by then
    Method method = Method::hardy_cross;
};

/// The resistance a regulator must add to drop a pressure at a quantity, N s^2/m^8, or zero when
/// no regulator is needed.
double regulator_resistance(double pressure, double quantity);

/// The natural ventilation pressure around a mesh: the sum of what gravity adds to each of its
/// branches walked in the mesh's direction, Pa.
double natural_ventilation(const Network& network, const Mesh& mesh);

/// The air distribution the solver found. Every vector holds one value per branch, in the order
/// of the network's branches, and quantities are positive when air flows from -> to.
struct Solution {
    std::vector<double> quantity;          ///< m^3/s
    std::vector<double> pressure_drop;     ///< frictional drop R Q|Q|, Pa
    std::vector<double> fan_pressure;      ///< pressure the branch's fan adds, Pa, 0 without one
    std::vector<double> natural_pressure;  ///< what gravity adds along the branch, Pa
    /// For a branch with a fixed quantity, the pressure a regulator in it must take up to hold the
    /// quantity, Pa. Negative when the split cannot pass the quantity unaided and needs a booster
    /// fan of that pressure instead. Zero for every other branch.
    std::vector<double> regulator_pressure;
    std::vector<Mesh> meshes;
    int iterations = 0;
    double last_correction = 0;  ///< the largest mesh correction in the final pass, m^3/s
};

/// Distributes the air by the Hardy Cross method: each mesh in turn is corrected by
/// -sum(h) / sum(dh/dQ) until the pressure around every mesh balances. Fans and the airways they
/// sit in are kept out of the spanning tree where possible.
///
/// An airway with a fixed quantity closes a mesh of its own whose flow is held at that quantity;
/// what is left of that mesh's pressure balance is the regulator the airway needs.
///
/// Where the air in the shafts is lighter or heavier than the air outside, gravity adds its own
/// pressure around each mesh, which the solver carries like a fan with a flat curve.
///
/// Throws bw::NetworkError when the network is in pieces or the iterations do not settle.
Solution solve(const Network& network, const SolveOptions& options = {});

}  // namespace bw
