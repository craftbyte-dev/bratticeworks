#pragma once

#include <ostream>
#include <string>
#include <string_view>
#include <vector>

#include "bratticeworks/network.hpp"
#include "bratticeworks/solver.hpp"

namespace bw {

/// How the schematic is drawn.
struct SchematicStyle {
    bool quantities = true;     ///< label each airway with its quantity
    double widest = 6.0;        ///< pen width of the airway carrying the most air
    bool left_to_right = true;  ///< lay the graph out across the page rather than down it
};

/// Writes the network as a Graphviz DOT graph: a node for each junction, the surface ones as
/// boxes, and an edge for each airway pointing the way the air goes, drawn heavier the more air
/// it carries. Fans are red and airways with a fixed quantity blue. Without a solution the
/// airways point the way they were drawn and all have the same weight.
void write_schematic(const Network& network, const Solution* solution, std::ostream& out,
                     const SchematicStyle& style = {});

/// A name quoted for DOT, with its quotes and backslashes escaped.
std::string dot_quote(std::string_view name);

/// A label of several lines quoted for DOT: each line escaped, then joined by DOT's own line
/// break so that it is not escaped in turn.
std::string dot_label(const std::vector<std::string>& lines);

}  // namespace bw
