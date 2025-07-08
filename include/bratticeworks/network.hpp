#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "bratticeworks/fan.hpp"

namespace bw {

/// A point where airways meet. Junctions marked as surface open to the atmosphere: the solver
/// treats all of them as one node, since air can pass between any two through the open air.
struct Junction {
    std::string name;
    double elevation = 0;  ///< metres above the mine datum
    bool surface = false;
};

/// An airway between two junctions. Air flowing from `from` to `to` counts as positive.
struct Branch {
    std::string id;
    std::size_t from = 0;
    std::size_t to = 0;
    double resistance = 0;                 ///< N s^2/m^8, friction and shock together
    std::optional<double> area;            ///< m^2, when known, for velocities
    double length = 0;                     ///< m, for reports only
    std::optional<double> fixed_quantity;  ///< m^3/s a regulator or booster must hold
    std::optional<std::size_t> fan;        ///< the fan installed in it, blowing from -> to
    std::optional<double> density;         ///< kg/m^3 of the air in it, when not the mine's
    std::optional<double> min_velocity;    ///< m/s the air must reach here, when not the usual
    std::optional<double> max_velocity;    ///< m/s the air may reach here, when not the usual
    std::string note;
};

/// A mine ventilation network: junctions, the branches between them and the air they carry.
class Network {
  public:
    std::string name;
    double density = 1.2;  ///< kg/m^3, the mean density of the mine air
    /// kg/m^3 of the open air at the surface. Natural ventilation comes from the difference
    /// between it and the air in the shafts; when it is not given it is taken as `density`.
    std::optional<double> outside_density;

    /// The density of the air in a branch.
    double density_in(std::size_t branch) const;

    /// The pressure that gravity gives the air going along a branch from -> to, Pa, measured
    /// against the outside air at the same depth. It is the branch's share of the natural
    /// ventilation pressure, and is zero when the branch's air is as dense as the outside air
    /// or the branch is level.
    double natural_pressure(std::size_t branch) const;

    /// Adds a junction and returns its index. Throws bw::InputError when the name is empty or
    /// already used.
    std::size_t add_junction(Junction j);

    /// Adds a fan and returns its index. Throws bw::InputError when the name is empty or taken.
    std::size_t add_fan(Fan f);

    /// Adds a branch and returns its index. Throws bw::InputError for an unknown junction or fan,
    /// an airway from a junction to itself, a duplicate id, a resistance below zero, a fan that
    /// is already installed elsewhere, or a fan in an airway with a fixed quantity.
    std::size_t add_branch(Branch b);

    const std::vector<Junction>& junctions() const noexcept { return junctions_; }
    const std::vector<Branch>& branches() const noexcept { return branches_; }
    const std::vector<Fan>& fans() const noexcept { return fans_; }
    const Fan& fan(std::size_t i) const { return fans_.at(i); }
    Fan& fan(std::size_t i) { return fans_.at(i); }
    Branch& branch(std::size_t i) { return branches_.at(i); }
    const Branch& branch(std::size_t i) const { return branches_.at(i); }
    const Junction& junction(std::size_t i) const { return junctions_.at(i); }

    std::optional<std::size_t> find_junction(std::string_view wanted) const;
    std::optional<std::size_t> find_branch(std::string_view id) const;
    std::optional<std::size_t> find_fan(std::string_view fan_name) const;

    /// The node each junction belongs to once every surface junction is merged into one.
    std::vector<std::size_t> node_map() const;

    /// The node a junction belongs to once every surface junction is merged into one.
    std::size_t node(std::size_t junction) const;

    /// How many nodes there are after merging the surface.
    std::size_t node_count() const;

    /// The number of branches meeting at each junction.
    std::vector<int> degrees() const;

    /// The node numbers of each connected part of the network; a network that can be solved has
    /// exactly one.
    std::vector<std::vector<std::size_t>> components() const;

    /// The names of the junctions that the surface node stands for.
    std::vector<std::string> surface_names() const;

  private:
    std::vector<Junction> junctions_;
    std::vector<Branch> branches_;
    std::vector<Fan> fans_;
};

}  // namespace bw
