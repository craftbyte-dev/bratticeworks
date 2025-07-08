#include "bratticeworks/network_reader.hpp"

#include <format>
#include <optional>
#include <string>
#include <vector>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/shock.hpp"
#include "bratticeworks/text.hpp"
#include "bratticeworks/units.hpp"

namespace bw {

namespace {

enum class Part { none, network, junctions, airways, fan };

/// Turns the figures of a file into the metric units the library works in.
struct Scale {
    bool imperial = false;

    double length(double v) const { return imperial ? units::metres(v) : v; }
    double area(double v) const { return imperial ? units::square_metres(v) : v; }
    double quantity(double v) const { return imperial ? units::cubic_metres_per_second(v) : v; }
    double pressure(double v) const { return imperial ? units::pascals_from_inches(v) : v; }
    double resistance(double v) const { return imperial ? units::resistance_si(v) : v; }
    double friction(double v) const { return imperial ? units::friction_factor_si(v) : v; }
    double density(double v) const { return imperial ? units::kilograms_per_cubic_metre(v) : v; }
    double power(double v) const { return imperial ? units::kilowatts(v) : v; }
    airway::Section section(const airway::Section& s) const {
        return {area(s.area), length(s.perimeter)};
    }
};

/// The units a value names, or an input error.
units::System system_named(std::string_view value) {
    auto sys = units::parse_system(value);
    if (!sys) {
        throw InputError(std::format("units are metric or imperial, not '{}'", value));
    }
    return *sys;
}

struct FanDraft {
    std::string name;
    int line = 0;
    int degree = 3;
    double density = 1.2;
    double speed = 1.0;
    std::string file;
    std::vector<FanPoint> points;
};

struct AirwayLine {
    int line = 0;
    std::vector<std::string> tokens;
};

double number(std::string_view s, std::string_view what) {
    auto v = text::number(s);
    if (!v) {
        throw InputError(std::format("{} '{}' is not a number", what, s));
    }
    return *v;
}

double positive(std::string_view s, std::string_view what) {
    double v = number(s, what);
    if (!(v > 0)) {
        throw InputError(std::format("{} must be positive, not {}", what, s));
    }
    return v;
}

/// Splits "key = value" around its first equals sign.
std::pair<std::string, std::string_view> key_value(std::string_view line) {
    auto eq = line.find('=');
    if (eq == std::string_view::npos) {
        throw InputError(std::format("expected key = value, not '{}'", line));
    }
    return {text::lower(text::trim(line.substr(0, eq))), text::trim(line.substr(eq + 1))};
}

void network_setting(Network& n, const Scale& scale, std::string_view line) {
    auto [key, value] = key_value(line);
    if (key == "units") {
        // Already taken up before the rest of the file was read.
        system_named(value);
    } else if (key == "name") {
        n.name = std::string(value);
    } else if (key == "density") {
        n.density = scale.density(positive(value, "density"));
    } else if (key == "outside") {
        n.outside_density = scale.density(positive(value, "outside density"));
    } else {
        throw InputError(std::format("unknown network setting '{}'", key));
    }
}

void junction_line(Network& n, const Scale& scale, std::string_view line) {
    auto f = text::fields(line);
    if (f.size() < 2 || f.size() > 3) {
        throw InputError("a junction is a name, an elevation and optionally the word surface");
    }
    bool surface = false;
    if (f.size() == 3) {
        if (!text::iequals(f[2], "surface")) {
            throw InputError(std::format("expected 'surface' after the elevation, not '{}'", f[2]));
        }
        surface = true;
    }
    n.add_junction({std::string(f[0]), scale.length(number(f[1], "elevation")), surface});
}

void fan_line(FanDraft& fan, Scale& scale, std::string_view line, bool own_units) {
    if (line.find('=') != std::string_view::npos) {
        auto [key, value] = key_value(line);
        if (key == "units" && own_units) {
            if (!fan.points.empty()) {
                throw InputError("give a fan curve's units before its points");
            }
            scale.imperial = system_named(value) == units::System::imperial;
        } else if (key == "degree") {
            auto d = text::integer(value);
            if (!d || *d < 1 || *d > 5) {
                throw InputError(std::format("a fan curve's degree is 1 to 5, not '{}'", value));
            }
            fan.degree = *d;
        } else if (key == "density") {
            fan.density = scale.density(positive(value, "density"));
        } else if (key == "speed" && !own_units) {
            fan.speed = positive(value, "speed ratio");
        } else if (key == "file" && !own_units) {
            if (!fan.points.empty()) {
                throw InputError("a fan takes its points from a file or lists them, not both");
            }
            fan.file = std::string(value);
        } else {
            throw InputError(std::format("unknown fan setting '{}'", key));
        }
        return;
    }
    if (!fan.file.empty()) {
        throw InputError("a fan takes its points from a file or lists them, not both");
    }
    auto f = text::row(line);
    if (f.size() < 2 || f.size() > 3) {
        throw InputError("a fan point is a quantity, a pressure and optionally a power");
    }
    FanPoint p{scale.quantity(number(f[0], "quantity")), scale.pressure(number(f[1], "pressure")),
               std::nullopt};
    if (f.size() == 3) {
        p.power = scale.power(number(f[2], "power"));
    }
    fan.points.push_back(p);
}

std::size_t junction_named(const Network& n, const std::string& name) {
    auto j = n.find_junction(name);
    if (!j) {
        throw InputError(std::format("unknown junction '{}'", name));
    }
    return *j;
}

void airway_line(Network& n, const Scale& scale, const std::vector<std::string>& t) {
    if (t.size() < 3) {
        throw InputError("an airway needs an id, a from junction and a to junction");
    }
    Branch b;
    b.id = t[0];
    b.from = junction_named(n, t[1]);
    b.to = junction_named(n, t[2]);
    std::optional<double> r;
    std::optional<double> k;
    std::optional<double> length;
    std::optional<airway::Section> section;
    std::vector<shock::Parsed> shocks;
    for (std::size_t i = 3; i < t.size(); ++i) {
        auto eq = t[i].find('=');
        if (eq == std::string::npos) {
            throw InputError(std::format("expected key=value, not '{}'", t[i]));
        }
        auto key = text::lower(t[i].substr(0, eq));
        std::string_view value = std::string_view(t[i]).substr(eq + 1);
        if (key == "r") {
            r = number(value, "resistance");
            if (*r < 0) {
                throw InputError(std::format("a resistance cannot be negative: {}", value));
            }
            r = scale.resistance(*r);
        } else if (key == "k") {
            auto lining = airway::lining_friction_factor(value);
            k = lining ? *lining : scale.friction(positive(value, "friction factor"));
        } else if (key == "l") {
            length = scale.length(positive(value, "length"));
        } else if (key == "section") {
            section = scale.section(airway::parse_section(value));
        } else if (key == "area") {
            b.area = scale.area(positive(value, "area"));
        } else if (key == "shock") {
            auto parsed = shock::parse(value);
            parsed.area = scale.area(parsed.area);
            shocks.push_back(parsed);
        } else if (key == "fan") {
            auto f = n.find_fan(value);
            if (!f) {
                throw InputError(std::format("unknown fan '{}'", value));
            }
            b.fan = *f;
        } else if (key == "fixed") {
            b.fixed_quantity = scale.quantity(positive(value, "fixed quantity"));
        } else if (key == "density") {
            b.density = scale.density(positive(value, "density"));
        } else if (key == "vmin") {
            b.min_velocity = scale.length(number(value, "velocity limit"));
        } else if (key == "vmax") {
            b.max_velocity = scale.length(positive(value, "velocity limit"));
        } else if (key == "note") {
            b.note = std::string(value);
        } else {
            throw InputError(std::format("unknown airway field '{}'", key));
        }
    }
    double total = r.value_or(0.0);
    if (k) {
        if (!length || !section) {
            throw InputError(
                std::format("airway {} needs k=, l= and section= together to work out its "
                            "resistance",
                            b.id));
        }
        total += airway::resistance(*k, *length, *section, n.density);
    }
    for (const auto& s : shocks) {
        double area = s.area > 0 ? s.area : (section ? section->area : 0.0);
        if (area == 0) {
            throw InputError(
                std::format("airway {} needs a section for its {} loss", b.id, s.description));
        }
        total += shock::resistance(s.factor, area, n.density);
    }
    if (!r && !k && shocks.empty() && !b.fan) {
        throw InputError(
            std::format("airway {} has no resistance: give r=, or k=, l= and "
                        "section=",
                        b.id));
    }
    b.resistance = total;
    if (section) {
        if (b.area) {
            throw InputError(std::format("airway {} gives both a section and an area", b.id));
        }
        b.area = section->area;
    }
    b.length = length.value_or(0.0);
    n.add_branch(std::move(b));
}

/// Runs f, giving any input error it throws the line it came from.
template <typename F>
void at_line(int line, F&& f) {
    try {
        f();
    } catch (const InputError& e) {
        if (e.line() > 0) {
            throw;
        }
        throw InputError(e.what(), line);
    }
}

/// The units the [network] section names, read before anything else so that every figure in the
/// file is taken in them wherever the sections fall.
Scale scale_of(std::string_view all) {
    Scale scale;
    bool in_network = false;
    for (const auto& [number, raw] : text::lines(all)) {
        auto line = text::strip_comment(raw);
        if (line.empty()) {
            continue;
        }
        if (line.front() == '[') {
            in_network = text::iequals(text::trim(line.substr(1, line.size() - 2)), "network");
            continue;
        }
        auto eq = line.find('=');
        if (in_network && eq != std::string_view::npos &&
            text::iequals(text::trim(line.substr(0, eq)), "units")) {
            at_line(number, [&] {
                scale.imperial =
                    system_named(text::trim(line.substr(eq + 1))) == units::System::imperial;
            });
        }
    }
    return scale;
}

}  // namespace

Network read_network(std::string_view all, const std::filesystem::path& base) {
    Network n;
    Part part = Part::none;
    Scale scale = scale_of(all);
    std::vector<FanDraft> fans;
    std::vector<AirwayLine> airways;

    for (const auto& [number, raw] : text::lines(all)) {
        auto line = text::strip_comment(raw);
        if (line.empty()) {
            continue;
        }
        at_line(number, [&] {
            if (line.front() == '[') {
                if (line.back() != ']') {
                    throw InputError(std::format("a section header ends with ']': {}", line));
                }
                auto name = text::trim(line.substr(1, line.size() - 2));
                auto words = text::fields(name);
                auto first = words.empty() ? std::string() : text::lower(words[0]);
                if (first == "network" && words.size() == 1) {
                    part = Part::network;
                } else if (first == "junctions" && words.size() == 1) {
                    part = Part::junctions;
                } else if (first == "airways" && words.size() == 1) {
                    part = Part::airways;
                } else if (first == "fan" && words.size() == 2) {
                    part = Part::fan;
                    FanDraft draft;
                    draft.name = std::string(words[1]);
                    draft.line = number;
                    fans.push_back(std::move(draft));
                } else {
                    throw InputError(std::format("unknown section [{}]", name));
                }
                return;
            }
            switch (part) {
                case Part::none:
                    throw InputError("everything in a network file belongs to a section");
                case Part::network:
                    network_setting(n, scale, line);
                    break;
                case Part::junctions:
                    junction_line(n, scale, line);
                    break;
                case Part::fan:
                    fan_line(fans.back(), scale, line, false);
                    break;
                case Part::airways:
                    airways.push_back({number, text::tokens(line)});
                    break;
            }
        });
    }

    for (auto& f : fans) {
        at_line(f.line, [&] {
            FanCurve curve;
            if (!f.file.empty()) {
                auto path = base / f.file;
                std::string body;
                try {
                    body = text::read_file(path);
                } catch (const InputError& e) {
                    // The message already names the file.
                    throw InputError(std::format("fan {}: {}", f.name, e.what()));
                }
                try {
                    curve = read_fan_curve(body);
                } catch (const InputError& e) {
                    throw InputError(
                        std::format("fan {}: {}: {}", f.name, path.generic_string(), e.what()));
                }
            } else {
                curve = FanCurve::fit(std::move(f.points), f.degree, f.density);
            }
            if (f.speed != 1.0) {
                curve = curve.scaled(f.speed, curve.density());
            }
            n.add_fan({f.name, curve});
        });
    }
    for (const auto& a : airways) {
        at_line(a.line, [&] { airway_line(n, scale, a.tokens); });
    }
    if (n.branches().empty()) {
        throw InputError("the network has no airways");
    }
    return n;
}

Network read_network(std::string_view text) {
    return read_network(text, std::filesystem::path("."));
}

Network read_network_file(const std::filesystem::path& path) {
    return read_network(text::read_file(path), path.parent_path());
}

FanCurve read_fan_curve(std::string_view all) {
    FanDraft fan;
    Scale scale;
    for (const auto& [number, raw] : text::lines(all)) {
        auto line = text::strip_comment(raw);
        if (!line.empty()) {
            at_line(number, [&] { fan_line(fan, scale, line, true); });
        }
    }
    if (fan.points.empty()) {
        throw InputError("the fan curve has no points");
    }
    return FanCurve::fit(std::move(fan.points), fan.degree, fan.density);
}

}  // namespace bw
