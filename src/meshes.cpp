#include "bratticeworks/meshes.hpp"

#include <algorithm>
#include <format>
#include <numeric>
#include <optional>

#include "bratticeworks/error.hpp"

namespace bw {

namespace {

class Forest {
  public:
    explicit Forest(std::size_t n) : parent_(n) { std::iota(parent_.begin(), parent_.end(), 0); }

    std::size_t find(std::size_t x) {
        while (parent_[x] != x) {
            parent_[x] = parent_[parent_[x]];
            x = parent_[x];
        }
        return x;
    }

    bool join(std::size_t a, std::size_t b) {
        a = find(a);
        b = find(b);
        if (a == b) {
            return false;
        }
        parent_[a] = b;
        return true;
    }

  private:
    std::vector<std::size_t> parent_;
};

struct Step {
    std::size_t node;
    std::size_t branch;
};

}  // namespace

std::vector<Mesh> fundamental_meshes(const Network& network, const std::vector<TreeRole>& roles) {
    const auto& branches = network.branches();
    if (roles.size() != branches.size()) {
        throw std::logic_error("one tree role is needed for each branch");
    }
    auto map = network.node_map();
    std::size_t nodes = network.node_count();
    auto parts = network.components();
    if (parts.size() > 1) {
        // Name a junction in the smallest piece so the engineer knows where to look.
        auto smallest = std::min_element(parts.begin(), parts.end(),
                                         [](auto& a, auto& b) { return a.size() < b.size(); });
        std::string name;
        for (std::size_t j = 0; j < map.size(); ++j) {
            if (map[j] == smallest->front()) {
                name = network.junction(j).name;
                break;
            }
        }
        throw NetworkError(
            std::format("the network is in {} pieces; junction {} is not connected to the rest",
                        parts.size(), name));
    }

    std::vector<std::size_t> order(branches.size());
    std::iota(order.begin(), order.end(), std::size_t{0});
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
        if (roles[a] != roles[b]) {
            return roles[a] < roles[b];
        }
        return branches[a].resistance < branches[b].resistance;
    });

    Forest forest(nodes);
    std::vector<bool> in_tree(branches.size(), false);
    std::size_t joined = 0;
    for (std::size_t b : order) {
        if (roles[b] == TreeRole::must_chord) {
            continue;
        }
        if (forest.join(map[branches[b].from], map[branches[b].to])) {
            in_tree[b] = true;
            ++joined;
        }
    }
    if (nodes > 0 && joined + 1 < nodes) {
        for (std::size_t b : order) {
            if (roles[b] == TreeRole::must_chord &&
                forest.find(map[branches[b].from]) != forest.find(map[branches[b].to])) {
                throw NetworkError(std::format(
                    "airway {} holds a fixed quantity but is the only way between two parts of "
                    "the network, so no regulator in it could set the flow",
                    branches[b].id));
            }
        }
    }

    // Root the tree at node 0 and record how each node is reached.
    std::vector<std::vector<Step>> adjacent(nodes);
    for (std::size_t b = 0; b < branches.size(); ++b) {
        if (in_tree[b]) {
            adjacent[map[branches[b].from]].push_back({map[branches[b].to], b});
            adjacent[map[branches[b].to]].push_back({map[branches[b].from], b});
        }
    }
    std::vector<std::optional<Step>> up(nodes);
    std::vector<std::size_t> depth(nodes, 0);
    std::vector<bool> seen(nodes, false);
    std::vector<std::size_t> queue{0};
    if (nodes > 0) {
        seen[0] = true;
    }
    for (std::size_t i = 0; i < queue.size(); ++i) {
        std::size_t u = queue[i];
        for (const auto& s : adjacent[u]) {
            if (!seen[s.node]) {
                seen[s.node] = true;
                up[s.node] = Step{u, s.branch};
                depth[s.node] = depth[u] + 1;
                queue.push_back(s.node);
            }
        }
    }

    auto sign_from = [&](std::size_t branch, std::size_t node) {
        return map[branches[branch].from] == node ? 1 : -1;
    };

    std::vector<Mesh> out;
    for (std::size_t c = 0; c < branches.size(); ++c) {
        if (in_tree[c]) {
            continue;
        }
        Mesh m;
        m.chord = c;
        m.branches.push_back({c, 1});
        // Walk from the chord's end back to its start through the tree: climb from both ends to
        // their common ancestor, then join the two halves.
        std::size_t a = map[branches[c].to];
        std::size_t b = map[branches[c].from];
        std::vector<MeshBranch> down;
        while (a != b) {
            if (depth[a] >= depth[b]) {
                auto s = *up[a];
                m.branches.push_back({s.branch, sign_from(s.branch, a)});
                a = s.node;
            } else {
                auto s = *up[b];
                // This half is walked downwards, from the ancestor towards the chord's start.
                down.push_back({s.branch, sign_from(s.branch, s.node)});
                b = s.node;
            }
        }
        m.branches.insert(m.branches.end(), down.rbegin(), down.rend());
        out.push_back(std::move(m));
    }
    return out;
}

std::vector<Mesh> fundamental_meshes(const Network& network) {
    return fundamental_meshes(network,
                              std::vector<TreeRole>(network.branches().size(), TreeRole::any));
}

}  // namespace bw
