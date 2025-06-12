#pragma once

#include <cstddef>
#include <vector>

#include "bratticeworks/network.hpp"

namespace bw {

/// How much one airway's resistance moves the air in the airway that matters.
struct Influence {
    std::size_t branch = 0;
    /// The change in the target's quantity, m^3/s, when this airway's resistance rises by the
    /// step.
    double change = 0;
    /// The elasticity: the percentage change in the target's quantity for each percent the
    /// airway's resistance rises.
    double elasticity = 0;
};

/// Raises each airway's resistance in turn by a small fraction, solves again, and ranks the
/// airways by how far the target airway's quantity moved, the strongest first. Airways with no
/// resistance of their own are left out. The network should have no fixed quantities, which
/// would hold the target still; freeze them into regulators first. Throws bw::InputError for a
/// fixed quantity, and bw::NetworkError when the network cannot be solved.
std::vector<Influence> sensitivity(const Network& network, std::size_t target, double step = 0.01);

}  // namespace bw
