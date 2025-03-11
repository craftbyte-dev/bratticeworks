#include "bratticeworks/shock.hpp"

#include <array>
#include <cmath>
#include <format>
#include <utility>
#include <vector>

#include "bratticeworks/error.hpp"
#include "bratticeworks/text.hpp"

namespace bw::shock {

namespace {

/// X for a ninety degree bend against the radius ratio, from the curves in the ventilation texts
/// for airways about as wide as they are high.
constexpr std::array<std::pair<double, double>, 6> right_angle{{
    {0.0, 1.20},
    {0.25, 0.80},
    {0.5, 0.55},
    {1.0, 0.32},
    {2.0, 0.22},
    {4.0, 0.18},
}};

void check_area(double a, std::string_view what) {
    if (!(a > 0) || !std::isfinite(a)) {
        throw InputError(std::format("{} must be positive, not {}", what, a));
    }
}

double field(const std::vector<std::string_view>& f, std::size_t i, std::string_view what) {
    auto v = text::number(f[i]);
    if (!v) {
        throw InputError(std::format("{} '{}' is not a number", what, f[i]));
    }
    return *v;
}

}  // namespace

double bend(double degrees, double radius_over_width) {
    if (!(degrees > 0 && degrees <= 180)) {
        throw InputError(std::format("a bend turns between 0 and 180 degrees, not {}", degrees));
    }
    if (!(radius_over_width >= 0)) {
        throw InputError(
            std::format("a bend's radius ratio cannot be negative: {}", radius_over_width));
    }
    double x90 = right_angle.back().second;
    for (std::size_t i = 1; i < right_angle.size(); ++i) {
        auto [r0, x0] = right_angle[i - 1];
        auto [r1, x1] = right_angle[i];
        if (radius_over_width <= r1) {
            x90 = x0 + (x1 - x0) * (radius_over_width - r0) / (r1 - r0);
            break;
        }
    }
    // The loss grows about in proportion to the angle turned.
    return x90 * degrees / 90.0;
}

double expansion(double from_area, double to_area) {
    check_area(from_area, "area before the expansion");
    check_area(to_area, "area after the expansion");
    if (to_area < from_area) {
        throw InputError(std::format("an expansion from {} to {} narrows; use a contraction",
                                     from_area, to_area));
    }
    double r = 1.0 - from_area / to_area;
    return r * r;
}

double contraction(double from_area, double to_area) {
    check_area(from_area, "area before the contraction");
    check_area(to_area, "area after the contraction");
    if (to_area > from_area) {
        throw InputError(std::format("a contraction from {} to {} widens; use an expansion",
                                     from_area, to_area));
    }
    return 0.5 * (1.0 - to_area / from_area);
}

double obstruction(double object_area, double airway_area, double drag) {
    check_area(object_area, "object area");
    check_area(airway_area, "airway area");
    double blocked = object_area / airway_area;
    if (blocked >= 1.0) {
        throw InputError(
            std::format("an object of {} m2 fills an airway of {} m2", object_area, airway_area));
    }
    double open = 1.0 - blocked;
    return drag * blocked / (open * open * open);
}

double resistance(double factor, double area, double density) {
    check_area(area, "area");
    return factor * density / (2.0 * area * area);
}

double equivalent_length(double factor, double area, double perimeter, double friction_factor) {
    // X rho / 2A^2 = k L per / A^3 at the density k is quoted for, 1.2 kg/m^3.
    return factor * 1.2 * area / (2.0 * friction_factor * perimeter);
}

Parsed parse(std::string_view s) {
    auto f = text::fields(s);
    if (f.empty()) {
        throw InputError("a shock loss is missing");
    }
    auto kind = text::lower(f[0]);
    if (kind == "entry" && f.size() == 1) {
        return {entry, 0, "entry"};
    }
    if (kind == "exit" && f.size() == 1) {
        return {exit, 0, "exit"};
    }
    if (kind == "bend" && f.size() == 3) {
        double deg = field(f, 1, "angle");
        double ratio = field(f, 2, "radius ratio");
        return {bend(deg, ratio), 0, std::format("bend {} r/w {}", deg, ratio)};
    }
    if ((kind == "expansion" || kind == "contraction") && f.size() == 3) {
        double a = field(f, 1, "area");
        double b = field(f, 2, "area");
        if (kind == "expansion") {
            return {expansion(a, b), a, std::format("expansion {} to {}", a, b)};
        }
        return {contraction(a, b), b, std::format("contraction {} to {}", a, b)};
    }
    if (kind == "obstruction" && (f.size() == 3 || f.size() == 4)) {
        double object = field(f, 1, "object area");
        double area = field(f, 2, "airway area");
        double drag = f.size() == 4 ? field(f, 3, "drag coefficient") : 1.2;
        return {obstruction(object, area, drag), area,
                std::format("obstruction {} in {}", object, area)};
    }
    throw InputError(std::format("unknown shock loss '{}'", s));
}

}  // namespace bw::shock
