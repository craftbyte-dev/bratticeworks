#pragma once

#include <filesystem>
#include <string_view>

#include "bratticeworks/network.hpp"

namespace bw {

/// Reads a network from the text of a network file.
///
/// The file is in sections. `[network]` holds `name = ...`, `density = ...` for the mine air and
/// `outside = ...` for the density of the open air at the surface, and `units = imperial` for a
/// file whose figures are in feet, cfm, inches of water, practical units of resistance, friction
/// factors of 10^-10 lbf min^2/ft^4, pounds per cubic foot and horsepower. `[junctions]` lists one
/// junction a line as its name, its elevation in metres and, for a shaft top or portal, the word
/// `surface`. Each `[fan NAME]` section holds optional `degree = ...` and `density = ...` lines and
/// then the manufacturer's points, one a line, as quantity, pressure and optionally shaft power in
/// kW; or `file = ...` naming a fan curve file, relative to the network file. A `speed = ...` line
/// runs the fan at that fraction of the speed its curve was drawn for. `[airways]` lists one airway
/// a line as its id, the junction it starts at, the junction it ends at, then any of:
///
///     r=0.012               a resistance in N s^2/m^8, measured or worked out elsewhere
///     k=0.012 or k=bolted   a friction factor, or a lining from the table
///     l=450                 the length, m
///     section="rect 5x4"    the cross section, as bw::airway::parse_section reads it
///     area=18.5             the area alone, m^2, for velocities, when the shape is not known
///     shock="bend 90 0.5"   a shock loss, as bw::shock::parse reads it; may be repeated
///     fan=main              the fan installed in the airway
///     fixed=25              a quantity, m^3/s, a regulator in the airway holds
///     density=1.16          the density of the air in the airway, for natural ventilation
///     vmin=0.5 vmax=4       the slowest and fastest air allowed here, m/s (ft/s in imperial)
///     note="past the sump"  anything worth printing beside the airway
///
/// An airway's resistance is the sum of its r, its Atkinson resistance from k, l and section at
/// the network's density, and its shocks. A `#` starts a comment. Sections may come in any order.
/// Throws bw::InputError naming the line at fault.
Network read_network(std::string_view text);

/// The same, reading any fan curve files the network names relative to a directory.
Network read_network(std::string_view text, const std::filesystem::path& base);

/// Reads a network file from disk, with fan curve files relative to its directory.
Network read_network_file(const std::filesystem::path& path);

/// Reads a fan curve on its own: the lines of a `[fan NAME]` section without the header, as
/// optional `units = ...`, `degree = ...` and `density = ...` settings and then one point a line.
FanCurve read_fan_curve(std::string_view text);

}  // namespace bw
