#pragma once

#include <cstddef>
#include <vector>

#include "bratticeworks/network.hpp"

namespace bw {

/// One branch of a mesh and whether it is walked along (+1) or against (-1) its direction.
struct MeshBranch {
    std::size_t branch = 0;
    int sign = 1;
};

/// A closed loop of the network made by one chord and the tree path back to its start. The
/// mesh runs in the direction of its chord, which comes first.
struct Mesh {
    std::size_t chord = 0;
    std::vector<MeshBranch> branches;
};

/// How each branch should be treated when the spanning tree is chosen.
enum class TreeRole {
    any,           ///< the tree may take it
    prefer_chord,  ///< a fan: best left out of the tree so it sits in a single mesh
    must_chord,    ///< a fixed quantity: it has to close a mesh of its own
};

/// The fundamental meshes of the network. The spanning tree is the one of least total resistance,
/// which leaves the stiff airways as chords; Hardy Cross converges fastest that way. Branches
/// marked must_chord are kept out of the tree, and those marked prefer_chord enter it only when
/// the network cannot be spanned without them.
///
/// Throws bw::NetworkError when the network is in more than one piece or a must_chord branch is
/// the only connection between two parts.
std::vector<Mesh> fundamental_meshes(const Network& network, const std::vector<TreeRole>& roles);

/// The same with every branch free to enter the tree.
std::vector<Mesh> fundamental_meshes(const Network& network);

}  // namespace bw
