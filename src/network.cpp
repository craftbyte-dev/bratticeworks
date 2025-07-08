#include "bratticeworks/network.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <numeric>

#include "bratticeworks/error.hpp"
#include "bratticeworks/units.hpp"

namespace bw {

std::size_t Network::add_junction(Junction j) {
    if (j.name.empty()) {
        throw InputError("a junction needs a name");
    }
    if (find_junction(j.name)) {
        throw InputError(std::format("junction '{}' is defined twice", j.name));
    }
    if (!std::isfinite(j.elevation)) {
        throw InputError(std::format("junction '{}' has no usable elevation", j.name));
    }
    junctions_.push_back(std::move(j));
    return junctions_.size() - 1;
}

std::size_t Network::add_fan(Fan f) {
    if (f.name.empty()) {
        throw InputError("a fan needs a name");
    }
    if (find_fan(f.name)) {
        throw InputError(std::format("fan '{}' is defined twice", f.name));
    }
    fans_.push_back(std::move(f));
    return fans_.size() - 1;
}

std::size_t Network::add_branch(Branch b) {
    if (b.id.empty()) {
        throw InputError("an airway needs an id");
    }
    if (find_branch(b.id)) {
        throw InputError(std::format("airway '{}' is defined twice", b.id));
    }
    if (b.from >= junctions_.size() || b.to >= junctions_.size()) {
        throw InputError(std::format("airway '{}' joins a junction that does not exist", b.id));
    }
    if (b.from == b.to) {
        throw InputError(
            std::format("airway '{}' runs from {} back to itself", b.id, junctions_[b.from].name));
    }
    if (junctions_[b.from].surface && junctions_[b.to].surface) {
        throw InputError(
            std::format("airway '{}' runs between two surface junctions, {} and {}, "
                        "which the atmosphere already joins",
                        b.id, junctions_[b.from].name, junctions_[b.to].name));
    }
    if (!(b.resistance >= 0) || !std::isfinite(b.resistance)) {
        throw InputError(std::format("airway '{}' has a resistance of {}; it must be zero or more",
                                     b.id, b.resistance));
    }
    if (b.area && !(*b.area > 0)) {
        throw InputError(std::format("airway '{}' has an area of {}", b.id, *b.area));
    }
    if ((b.min_velocity && !(*b.min_velocity >= 0)) || (b.max_velocity && !(*b.max_velocity > 0)) ||
        (b.min_velocity && b.max_velocity && *b.min_velocity >= *b.max_velocity)) {
        throw InputError(std::format("airway '{}' has velocity limits that leave no room", b.id));
    }
    if (b.density && !(*b.density > 0)) {
        throw InputError(std::format("airway '{}' has an air density of {}", b.id, *b.density));
    }
    if (b.fixed_quantity && !(*b.fixed_quantity > 0)) {
        throw InputError(
            std::format("airway '{}' is fixed at {} m3/s; give the quantity along "
                        "the airway's direction",
                        b.id, *b.fixed_quantity));
    }
    if (b.fan) {
        if (*b.fan >= fans_.size()) {
            throw InputError(std::format("airway '{}' names a fan that does not exist", b.id));
        }
        for (const auto& other : branches_) {
            if (other.fan == b.fan) {
                throw InputError(std::format("fan '{}' is installed in both {} and {}",
                                             fans_[*b.fan].name, other.id, b.id));
            }
        }
        if (b.fixed_quantity) {
            throw InputError(std::format(
                "airway '{}' has both a fan and a fixed quantity; fix the quantity in another "
                "airway of the same split",
                b.id));
        }
    }
    branches_.push_back(std::move(b));
    return branches_.size() - 1;
}

double Network::density_in(std::size_t branch) const {
    return branches_.at(branch).density.value_or(density);
}

double Network::natural_pressure(std::size_t branch) const {
    const auto& b = branches_.at(branch);
    double fall = junctions_[b.from].elevation - junctions_[b.to].elevation;
    return (density_in(branch) - outside_density.value_or(density)) * units::gravity * fall;
}

std::optional<std::size_t> Network::find_junction(std::string_view wanted) const {
    for (std::size_t i = 0; i < junctions_.size(); ++i) {
        if (junctions_[i].name == wanted) {
            return i;
        }
    }
    return std::nullopt;
}

std::optional<std::size_t> Network::find_branch(std::string_view id) const {
    for (std::size_t i = 0; i < branches_.size(); ++i) {
        if (branches_[i].id == id) {
            return i;
        }
    }
    return std::nullopt;
}

std::vector<std::size_t> Network::node_map() const {
    // Junctions are numbered in order, except that every surface junction takes the number the
    // first one was given.
    std::vector<std::size_t> out(junctions_.size());
    std::optional<std::size_t> surface;
    std::size_t next = 0;
    for (std::size_t i = 0; i < junctions_.size(); ++i) {
        if (junctions_[i].surface) {
            if (!surface) {
                surface = next++;
            }
            out[i] = *surface;
        } else {
            out[i] = next++;
        }
    }
    return out;
}

std::optional<std::size_t> Network::find_fan(std::string_view fan_name) const {
    for (std::size_t i = 0; i < fans_.size(); ++i) {
        if (fans_[i].name == fan_name) {
            return i;
        }
    }
    return std::nullopt;
}

std::size_t Network::node(std::size_t junction) const {
    return node_map().at(junction);
}

std::size_t Network::node_count() const {
    auto map = node_map();
    return map.empty() ? 0 : *std::max_element(map.begin(), map.end()) + 1;
}

std::vector<int> Network::degrees() const {
    std::vector<int> d(junctions_.size(), 0);
    for (const auto& b : branches_) {
        ++d[b.from];
        ++d[b.to];
    }
    return d;
}

std::vector<std::vector<std::size_t>> Network::components() const {
    std::size_t n = node_count();
    std::vector<std::size_t> parent(n);
    std::iota(parent.begin(), parent.end(), std::size_t{0});
    auto find = [&](std::size_t x) {
        while (parent[x] != x) {
            parent[x] = parent[parent[x]];
            x = parent[x];
        }
        return x;
    };
    auto map = node_map();
    for (const auto& b : branches_) {
        parent[find(map[b.from])] = find(map[b.to]);
    }
    std::vector<std::vector<std::size_t>> out;
    std::vector<std::optional<std::size_t>> slot(n);
    for (std::size_t i = 0; i < n; ++i) {
        auto root = find(i);
        if (!slot[root]) {
            slot[root] = out.size();
            out.emplace_back();
        }
        out[*slot[root]].push_back(i);
    }
    return out;
}

std::vector<std::string> Network::surface_names() const {
    std::vector<std::string> out;
    for (const auto& j : junctions_) {
        if (j.surface) {
            out.push_back(j.name);
        }
    }
    return out;
}

}  // namespace bw
