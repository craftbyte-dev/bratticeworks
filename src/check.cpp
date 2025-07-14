#include "bratticeworks/check.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>

#include "bratticeworks/results.hpp"

namespace bw {

namespace {

using Level = Finding::Level;

/// The strongly connected parts of the flow underground, by Tarjan's method. Each part with more
/// than one node is a loop the air goes round without coming to the surface.
std::vector<std::vector<std::size_t>> loops(std::size_t nodes,
                                            const std::vector<std::vector<std::size_t>>& next) {
    std::vector<int> index(nodes, -1);
    std::vector<int> low(nodes, 0);
    std::vector<bool> on_stack(nodes, false);
    std::vector<std::size_t> stack;
    std::vector<std::vector<std::size_t>> out;
    int counter = 0;
    std::function<void(std::size_t)> visit = [&](std::size_t v) {
        index[v] = low[v] = counter++;
        stack.push_back(v);
        on_stack[v] = true;
        for (std::size_t w : next[v]) {
            if (index[w] < 0) {
                visit(w);
                low[v] = std::min(low[v], low[w]);
            } else if (on_stack[w]) {
                low[v] = std::min(low[v], index[w]);
            }
        }
        if (low[v] == index[v]) {
            std::vector<std::size_t> part;
            std::size_t w = 0;
            do {
                w = stack.back();
                stack.pop_back();
                on_stack[w] = false;
                part.push_back(w);
            } while (w != v);
            if (part.size() > 1) {
                std::sort(part.begin(), part.end());
                out.push_back(std::move(part));
            }
        }
    };
    for (std::size_t v = 0; v < nodes; ++v) {
        if (index[v] < 0) {
            visit(v);
        }
    }
    std::sort(out.begin(), out.end());
    return out;
}

void recirculation(const Network& n, const Solution& s, const CheckLimits& limits,
                   std::vector<Finding>& out) {
    auto map = n.node_map();
    std::size_t nodes = n.node_count();
    std::vector<bool> surface(nodes, false);
    for (std::size_t j = 0; j < map.size(); ++j) {
        if (n.junction(j).surface) {
            surface[map[j]] = true;
        }
    }
    // Follow the air, leaving out the surface: passing through the open air is not recirculation.
    std::vector<std::vector<std::size_t>> next(nodes);
    for (std::size_t b = 0; b < n.branches().size(); ++b) {
        double q = s.quantity[b];
        if (std::abs(q) < limits.still) {
            continue;
        }
        std::size_t from = map[n.branch(b).from];
        std::size_t to = map[n.branch(b).to];
        if (q < 0) {
            std::swap(from, to);
        }
        if (!surface[from] && !surface[to]) {
            next[from].push_back(to);
        }
    }
    for (const auto& part : loops(nodes, next)) {
        std::vector<std::string> fans;
        std::string first;
        for (std::size_t b = 0; b < n.branches().size(); ++b) {
            const auto& br = n.branch(b);
            bool inside = std::binary_search(part.begin(), part.end(), map[br.from]) &&
                          std::binary_search(part.begin(), part.end(), map[br.to]);
            if (!inside || std::abs(s.quantity[b]) < limits.still) {
                continue;
            }
            if (first.empty()) {
                first = br.id;
            }
            if (br.fan) {
                fans.push_back(n.fan(*br.fan).name);
            }
        }
        if (!fans.empty()) {
            out.push_back({Level::problem, first,
                           std::format("fan {} recirculates air round a loop of {} junctions that "
                                       "never reaches the surface",
                                       fans.front(), part.size())});
        } else {
            out.push_back({Level::warning, first,
                           std::format("air circulates round a loop of {} junctions without "
                                       "reaching the surface",
                                       part.size())});
        }
    }
}

}  // namespace

std::vector<Finding> lint(const Network& n) {
    std::vector<Finding> out;
    for (std::size_t f = 0; f < n.fans().size(); ++f) {
        bool used = std::any_of(n.branches().begin(), n.branches().end(),
                                [&](const Branch& b) { return b.fan == f; });
        if (!used) {
            out.push_back({Level::warning, n.fan(f).name, "is not installed in any airway"});
        }
    }
    auto degree = n.degrees();
    for (std::size_t j = 0; j < degree.size(); ++j) {
        if (degree[j] == 0) {
            // The network cannot be solved with it, so this is more than a warning.
            out.push_back({Level::problem, n.junction(j).name, "is not reached by any airway"});
        }
    }
    const auto& branches = n.branches();
    for (std::size_t i = 0; i < branches.size(); ++i) {
        const auto& b = branches[i];
        if (b.resistance == 0 && !b.fan) {
            out.push_back({Level::problem, b.id,
                           "has no resistance and no fan, so it shorts out the airways beside it"});
        }
        for (std::size_t k = 0; k < i; ++k) {
            const auto& a = branches[k];
            bool same_ends =
                (a.from == b.from && a.to == b.to) || (a.from == b.to && a.to == b.from);
            if (same_ends && a.resistance == b.resistance && !a.fan && !b.fan) {
                out.push_back({Level::note, b.id,
                               std::format("joins the same junctions as {} with the same "
                                           "resistance; is it entered twice?",
                                           a.id)});
            }
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const Finding& a, const Finding& b) {
        return static_cast<int>(a.level) > static_cast<int>(b.level);
    });
    return out;
}

const char* level_name(Finding::Level level) {
    switch (level) {
        case Level::note:
            return "note";
        case Level::warning:
            return "warning";
        case Level::problem:
            return "problem";
    }
    return "note";
}

std::vector<Finding> check(const Network& n, const Solution& s, const CheckLimits& limits) {
    std::vector<Finding> out;
    const auto& branches = n.branches();
    for (std::size_t i = 0; i < branches.size(); ++i) {
        const auto& b = branches[i];
        double q = s.quantity[i];
        if (std::abs(q) < limits.still) {
            if (!b.fan) {
                out.push_back({Level::warning, b.id, "carries almost no air"});
            }
            continue;
        }
        if (q < 0) {
            out.push_back({Level::note, b.id,
                           std::format("air flows from {} to {}, against the way it was drawn",
                                       n.junction(b.to).name, n.junction(b.from).name)});
        }
        if (auto v = velocity(n, s, i)) {
            double speed = std::abs(*v);
            // An airway's own limits, from the network file, come before the usual ones.
            double lowest = b.min_velocity.value_or(limits.min_velocity);
            double highest = b.max_velocity.value_or(limits.max_velocity);
            if (speed < lowest) {
                out.push_back({Level::warning, b.id,
                               std::format("air moves at {:.2f} m/s, below the {:.2f} m/s limit",
                                           speed, lowest)});
            } else if (speed > highest) {
                out.push_back({Level::warning, b.id,
                               std::format("air moves at {:.2f} m/s, above the {:.2f} m/s limit",
                                           speed, highest)});
            }
        }
        if (b.fixed_quantity && s.regulator_pressure[i] < 0) {
            out.push_back({Level::problem, b.id,
                           std::format("cannot pass {:.2f} m3/s without a booster of {:.0f} Pa", q,
                                       -s.regulator_pressure[i])});
        }
    }
    auto degree = n.degrees();
    for (std::size_t j = 0; j < degree.size(); ++j) {
        if (degree[j] == 1 && !n.junction(j).surface) {
            out.push_back({Level::warning, n.junction(j).name,
                           "is reached by only one airway, so no air passes it"});
        }
    }
    for (const auto& d : fan_duties(n, s)) {
        const auto& name = n.fan(d.fan).name;
        if (d.quantity <= 0) {
            out.push_back({Level::problem, name, "is passing no air or running backwards"});
        } else if (d.stalled) {
            out.push_back({Level::problem, name,
                           std::format("is stalled at {:.2f} m3/s, left of its peak at {:.2f} m3/s",
                                       d.quantity, n.fan(d.fan).curve.stall_quantity())});
        } else if (d.off_curve) {
            out.push_back({Level::warning, name,
                           std::format("runs at {:.2f} m3/s, beyond the points its curve was "
                                       "fitted to",
                                       d.quantity)});
        } else if (d.efficiency && *d.efficiency < limits.min_efficiency) {
            out.push_back({Level::warning, name,
                           std::format("runs at {:.0f}% efficiency, below the {:.0f}% expected; "
                                       "a new blade angle or speed would save power",
                                       *d.efficiency * 100.0, limits.min_efficiency * 100.0)});
        }
    }
    recirculation(n, s, limits, out);
    std::stable_sort(out.begin(), out.end(), [](const Finding& a, const Finding& b) {
        return static_cast<int>(a.level) > static_cast<int>(b.level);
    });
    return out;
}

}  // namespace bw
