#include "bratticeworks/scenario.hpp"

#include <cmath>
#include <format>
#include <utility>

#include "bratticeworks/error.hpp"
#include "bratticeworks/text.hpp"

namespace bw::scenario {

namespace {

double value(std::string_view s, std::string_view what) {
    auto v = text::number(s);
    if (!v) {
        throw InputError(std::format("{} '{}' is not a number", what, s));
    }
    return *v;
}

std::size_t airway(const Network& n, const std::string& id) {
    auto b = n.find_branch(id);
    if (!b) {
        throw InputError(std::format("no airway '{}' to change", id));
    }
    return *b;
}

std::size_t fan(const Network& n, const std::string& name) {
    auto f = n.find_fan(name);
    if (!f) {
        throw InputError(std::format("no fan '{}' to change", name));
    }
    return *f;
}

/// The branch a fan is installed in.
std::optional<std::size_t> installed(const Network& n, std::size_t f) {
    for (std::size_t b = 0; b < n.branches().size(); ++b) {
        if (n.branch(b).fan == f) {
            return b;
        }
    }
    return std::nullopt;
}

}  // namespace

Change parse(std::string_view s) {
    auto f = text::fields(s);
    if (f.empty()) {
        throw InputError("a change is missing");
    }
    auto verb = text::lower(f[0]);
    Change c;
    auto need = [&](std::size_t words, const char* form) {
        if (f.size() != words) {
            throw InputError(std::format("expected '{}', not '{}'", form, s));
        }
        c.target = std::string(f[1]);
    };
    if (verb == "stop") {
        need(2, "stop FAN");
        c.kind = Change::Kind::stop;
    } else if (verb == "speed") {
        need(3, "speed FAN RATIO");
        c.kind = Change::Kind::speed;
        c.value = value(f[2], "speed ratio");
    } else if (verb == "resistance") {
        need(3, "resistance AIRWAY R");
        c.kind = Change::Kind::resistance;
        c.value = value(f[2], "resistance");
    } else if (verb == "scale") {
        need(3, "scale AIRWAY FACTOR");
        c.kind = Change::Kind::scale;
        c.value = value(f[2], "factor");
    } else if (verb == "close") {
        if (f.size() == 2) {
            need(2, "close AIRWAY [R]");
            c.value = default_stopping;
        } else {
            need(3, "close AIRWAY [R]");
            c.value = value(f[2], "stopping resistance");
        }
        c.kind = Change::Kind::close;
    } else if (verb == "reverse") {
        if (f.size() == 2) {
            need(2, "reverse FAN [SHARE]");
            c.value = default_reversal;
        } else {
            need(3, "reverse FAN [SHARE]");
            c.value = value(f[2], "share of the forward quantity");
        }
        c.kind = Change::Kind::reverse;
    } else if (verb == "unfix") {
        need(2, "unfix AIRWAY");
        c.kind = Change::Kind::unfix;
    } else {
        throw InputError(std::format(
            "unknown change '{}': use stop, speed, resistance, scale, close, unfix or reverse",
            f[0]));
    }
    return c;
}

Network freeze(const Network& network, const Solution& solution) {
    Network out = network;
    for (std::size_t b = 0; b < out.branches().size(); ++b) {
        auto& br = out.branch(b);
        if (!br.fixed_quantity) {
            continue;
        }
        br.resistance += regulator_resistance(solution.regulator_pressure[b], solution.quantity[b]);
        br.fixed_quantity.reset();
    }
    return out;
}

Network apply(const Network& network, const std::vector<Change>& changes) {
    Network out = network;
    for (const auto& c : changes) {
        switch (c.kind) {
            case Change::Kind::stop: {
                auto where = installed(out, fan(out, c.target));
                if (where) {
                    out.branch(*where).fan.reset();
                }
                break;
            }
            case Change::Kind::speed: {
                if (!(c.value > 0)) {
                    throw InputError(std::format("a fan cannot run at {} of its speed", c.value));
                }
                auto& f = out.fan(fan(out, c.target));
                f.curve = f.curve.scaled(c.value, f.curve.density());
                break;
            }
            case Change::Kind::resistance:
            case Change::Kind::close:
                if (!(c.value >= 0) || !std::isfinite(c.value)) {
                    throw InputError(std::format("a resistance cannot be {}", c.value));
                }
                if (c.kind == Change::Kind::close) {
                    out.branch(airway(out, c.target)).resistance += c.value;
                } else {
                    out.branch(airway(out, c.target)).resistance = c.value;
                }
                break;
            case Change::Kind::scale:
                if (!(c.value >= 0) || !std::isfinite(c.value)) {
                    throw InputError(std::format("cannot scale a resistance by {}", c.value));
                }
                out.branch(airway(out, c.target)).resistance *= c.value;
                break;
            case Change::Kind::unfix:
                out.branch(airway(out, c.target)).fixed_quantity.reset();
                break;
            case Change::Kind::reverse: {
                if (!(c.value > 0 && c.value <= 1)) {
                    throw InputError(std::format(
                        "a reversed fan gives a share of its forward air from 0 to 1, not {}",
                        c.value));
                }
                auto f = fan(out, c.target);
                auto where = installed(out, f);
                if (!where) {
                    throw InputError(
                        std::format("fan '{}' is not installed, so cannot be reversed", c.target));
                }
                // The fan now blows the other way along its airway, with the quantity it gives
                // cut as the fan laws would cut it by speed.
                auto& b = out.branch(*where);
                std::swap(b.from, b.to);
                auto& fn = out.fan(f);
                fn.curve = fn.curve.scaled(c.value, fn.curve.density());
                break;
            }
        }
    }
    return out;
}

std::optional<double> Difference::relative() const {
    if (std::abs(before) < 1e-12) {
        return std::nullopt;
    }
    return change() / std::abs(before);
}

bool Difference::reversed() const {
    // Air that has all but stopped has no direction to have reversed.
    constexpr double still = 1e-6;
    return (before > still && after < -still) || (before < -still && after > still);
}

std::vector<Difference> compare(const Network& before_network, const Solution& before,
                                const Network& after_network, const Solution& after) {
    auto out = compare(before, after);
    for (auto& d : out) {
        const auto& a = before_network.branch(d.branch);
        const auto& b = after_network.branch(d.branch);
        if (a.from == b.to && a.to == b.from) {
            d.after = -d.after;
        }
    }
    return out;
}

std::vector<Difference> compare(const Solution& before, const Solution& after) {
    if (before.quantity.size() != after.quantity.size()) {
        throw std::logic_error("solutions of different networks cannot be compared");
    }
    std::vector<Difference> out;
    for (std::size_t b = 0; b < before.quantity.size(); ++b) {
        out.push_back({b, before.quantity[b], after.quantity[b]});
    }
    return out;
}

}  // namespace bw::scenario
