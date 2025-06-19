#pragma once

#include <ostream>

#include "bratticeworks/network.hpp"

namespace bw {

/// Writes a network as a network file that reads back to the same network: every resistance as
/// r= in N s^2/m^8, every known section as its area and perimeter, the fans with the points their
/// curves were fitted to, and the densities, fixed quantities and notes. The figures are metric
/// whatever units the network was first read in.
void write_network(const Network& network, std::ostream& out);

}  // namespace bw
