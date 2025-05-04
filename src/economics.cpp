#include "bratticeworks/economics.hpp"

#include <cmath>
#include <format>
#include <numbers>

#include "bratticeworks/error.hpp"
#include "bratticeworks/numeric.hpp"

namespace bw::economics {

namespace {

void check(double quantity, double length, double friction_factor, const Shape& shape,
           const Costs& costs) {
    auto positive = [](double v, const char* what) {
        if (!(v > 0) || !std::isfinite(v)) {
            throw InputError(std::format("{} must be positive, not {}", what, v));
        }
    };
    positive(quantity, "the quantity");
    positive(length, "the length");
    positive(friction_factor, "the friction factor");
    positive(shape.aspect, "the aspect ratio");
    positive(costs.fan_efficiency, "the fan efficiency");
    if (costs.fan_efficiency > 1) {
        throw InputError("a fan cannot be more than 100 percent efficient");
    }
    if (costs.years < 1) {
        throw InputError(std::format("an airway must last at least a year, not {}", costs.years));
    }
}

}  // namespace

double capital_recovery(double interest, int years) {
    if (years < 1) {
        throw InputError(std::format("a loan runs for at least a year, not {}", years));
    }
    if (interest == 0) {
        return 1.0 / years;
    }
    double grow = std::pow(1.0 + interest, years);
    return interest * grow / (grow - 1.0);
}

Option cost(double area, double quantity, double length, double friction_factor, const Shape& shape,
            const Costs& costs) {
    check(quantity, length, friction_factor, shape, costs);
    if (!(area > 0)) {
        throw InputError(std::format("an airway's area must be positive, not {}", area));
    }
    Option o;
    o.area = area;
    if (shape.circular) {
        o.perimeter = 2.0 * std::sqrt(std::numbers::pi * area);
    } else {
        double height = std::sqrt(area / shape.aspect);
        o.perimeter = 2.0 * (height + shape.aspect * height);
    }
    o.resistance = friction_factor * length * o.perimeter / (area * area * area);
    o.pressure = o.resistance * quantity * quantity;
    o.air_power = o.pressure * quantity / 1000.0;
    o.capital = costs.excavation * area * length * capital_recovery(costs.interest, costs.years);
    o.operating = o.air_power / costs.fan_efficiency * costs.hours * costs.energy;
    return o;
}

Option optimum(double quantity, double length, double friction_factor, const Shape& shape,
               const Costs& costs, double smallest, double largest) {
    check(quantity, length, friction_factor, shape, costs);
    if (!(smallest > 0) || !(largest > smallest)) {
        throw InputError(std::format("cannot search areas from {} to {}", smallest, largest));
    }
    // Capital grows with the area and power falls with its cube to the fourth, so the total has
    // a single least value; search the logarithm of the area to treat both ends evenly.
    auto total = [&](double log_area) {
        return cost(std::exp(log_area), quantity, length, friction_factor, shape, costs).total();
    };
    double best = numeric::golden_minimum(total, std::log(smallest), std::log(largest), 1e-10);
    return cost(std::exp(best), quantity, length, friction_factor, shape, costs);
}

}  // namespace bw::economics
