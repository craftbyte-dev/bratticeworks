#include "bratticeworks/airway.hpp"

#include <array>
#include <cmath>
#include <format>
#include <numbers>

#include "bratticeworks/error.hpp"
#include "bratticeworks/text.hpp"
#include "bratticeworks/units.hpp"

namespace bw::airway {

namespace {

void check_positive(double v, std::string_view what) {
    if (!(v > 0) || !std::isfinite(v)) {
        throw InputError(std::format("{} must be positive, not {}", what, v));
    }
}

double positive(std::string_view field, std::string_view what) {
    auto v = text::number(field);
    if (!v) {
        throw InputError(std::format("{} '{}' is not a number", what, field));
    }
    check_positive(*v, what);
    return *v;
}

/// "5.0x4.2" as a width and a height.
std::pair<double, double> dimensions(std::string_view s) {
    auto at = s.find_first_of("xX");
    if (at == std::string_view::npos) {
        throw InputError(std::format("expected width x height, as 5.0x4.2, not '{}'", s));
    }
    return {positive(s.substr(0, at), "width"), positive(s.substr(at + 1), "height")};
}

constexpr std::array<Lining, 10> table{{
    {"concrete", 0.004, "smooth concrete or steel lining"},
    {"shotcrete", 0.0055, "sprayed concrete over rock"},
    {"meshed", 0.008, "rock bolted and meshed, regular profile"},
    {"bolted", 0.012, "rock bolted drive, average overbreak"},
    {"arches", 0.014, "steel arches with lagging"},
    {"irregular", 0.016, "unsupported rock, irregular sides"},
    {"conveyor", 0.017, "roadway carrying a belt conveyor"},
    {"timbered", 0.025, "timber sets at one metre centres"},
    {"shaft", 0.035, "shaft with buntons, guides and pipes"},
    {"longwall", 0.040, "longwall face with powered supports"},
}};

}  // namespace

Section rectangular(double width, double height) {
    check_positive(width, "width");
    check_positive(height, "height");
    return {width * height, 2.0 * (width + height)};
}

Section arched(double width, double height) {
    check_positive(width, "width");
    double wall = height - width / 2.0;
    if (!(wall >= 0)) {
        throw InputError(
            std::format("an arched drive {} wide needs a height of at least {} to the crown", width,
                        width / 2));
    }
    double r = width / 2.0;
    return {width * wall + std::numbers::pi * r * r / 2.0,
            width + 2.0 * wall + std::numbers::pi * r};
}

Section circular(double diameter) {
    check_positive(diameter, "diameter");
    return {std::numbers::pi * diameter * diameter / 4.0, std::numbers::pi * diameter};
}

Section parse_section(std::string_view s) {
    auto f = text::fields(s);
    if (f.empty()) {
        throw InputError("an airway section is missing");
    }
    auto kind = text::lower(f[0]);
    if ((kind == "rect" || kind == "arch") && f.size() == 2) {
        auto [w, h] = dimensions(f[1]);
        return kind == "rect" ? rectangular(w, h) : arched(w, h);
    }
    if (kind == "circle" && f.size() == 2) {
        return circular(positive(f[1], "diameter"));
    }
    if (kind == "area" && f.size() == 4 && text::iequals(f[2], "per")) {
        Section out{positive(f[1], "area"), positive(f[3], "perimeter")};
        // No shape encloses more area for its perimeter than a circle.
        if (out.perimeter * out.perimeter < 4.0 * std::numbers::pi * out.area * (1 - 1e-9)) {
            throw InputError(std::format("a perimeter of {} cannot enclose an area of {}",
                                         out.perimeter, out.area));
        }
        return out;
    }
    throw InputError(
        std::format("unknown section '{}': use rect WxH, arch WxH, circle D or area A per P", s));
}

std::span<const Lining> linings() {
    return table;
}

std::optional<double> lining_friction_factor(std::string_view name) {
    for (const auto& l : table) {
        if (text::iequals(l.name, name)) {
            return l.friction_factor;
        }
    }
    return std::nullopt;
}

double resistance(double friction_factor, double length, const Section& section, double density) {
    double a = section.area;
    return friction_factor * length * section.perimeter / (a * a * a) *
           (density / units::standard_density);
}

double friction_factor(double resistance, double length, const Section& section, double density) {
    double a = section.area;
    return resistance * a * a * a / (length * section.perimeter) *
           (units::standard_density / density);
}

double pressure_drop(double resistance, double quantity) {
    return resistance * quantity * std::abs(quantity);
}

double quantity(double resistance, double pressure_drop) {
    return std::copysign(std::sqrt(std::abs(pressure_drop) / resistance), pressure_drop);
}

double velocity(double quantity, const Section& section) {
    return quantity / section.area;
}

double series(std::span<const double> resistances) {
    double total = 0;
    for (double r : resistances) {
        total += r;
    }
    return total;
}

double parallel(std::span<const double> resistances) {
    double conductance = 0;
    for (double r : resistances) {
        if (r <= 0) {
            // An airway with no resistance shorts out everything beside it.
            return 0;
        }
        conductance += 1.0 / std::sqrt(r);
    }
    if (conductance == 0) {
        throw InputError("no airways in parallel");
    }
    return 1.0 / (conductance * conductance);
}

}  // namespace bw::airway
