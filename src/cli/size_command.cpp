#include <cmath>
#include <format>
#include <numbers>

#include "bratticeworks/airway.hpp"
#include "bratticeworks/economics.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/text.hpp"
#include "commands.hpp"

namespace bw::cli {

namespace {

/// The driven dimensions of an area: "5.20 x 4.33 m" or "6.10 m diameter".
std::string dimensions(double area, const economics::Shape& shape) {
    if (shape.circular) {
        return std::format("{:.2f} m diameter", std::sqrt(4.0 * area / std::numbers::pi));
    }
    double height = std::sqrt(area / shape.aspect);
    return std::format("{:.2f} x {:.2f} m", shape.aspect * height, height);
}

std::string money(double v) {
    return std::format("{:.0f}", v);
}

}  // namespace

int size_command(Args& args, Streams& io) {
    double quantity = required(args, "quantity");
    double length = args.number("length").value_or(1000.0);
    auto k_text = args.option("k").value_or("bolted");
    economics::Shape shape;
    shape.circular = args.flag("shaft");
    shape.aspect = args.number("aspect").value_or(1.0);
    economics::Costs costs;
    costs.excavation = args.number("excavation").value_or(costs.excavation);
    costs.interest = args.number("interest").value_or(costs.interest * 100.0) / 100.0;
    auto years = args.number("years").value_or(costs.years);
    costs.energy = args.number("energy").value_or(costs.energy);
    costs.hours = args.number("hours").value_or(costs.hours);
    costs.fan_efficiency = args.number("efficiency").value_or(costs.fan_efficiency * 100.0) / 100.0;
    args.finish(0, 0);
    if (years != std::floor(years)) {
        throw UsageError("--years takes a whole number of years");
    }
    costs.years = static_cast<int>(years);
    auto lining = airway::lining_friction_factor(k_text);
    auto k = lining ? lining : text::number(k_text);
    if (!k) {
        throw UsageError(std::format("--k takes a friction factor or a lining, not '{}'", k_text));
    }
    auto best = economics::optimum(quantity, length, *k, shape, costs);
    io.out << std::format(
        "{:.1f} m3/s over {:.0f} m at k = {:.4f}: the cheapest airway is "
        "{:.1f} m2, {}\n",
        quantity, length, *k, best.area, dimensions(best.area, shape));
    io.out << std::format(
        "air at {:.2f} m/s, {:.0f} Pa and {:.1f} kW; {} a year to drive and {} "
        "to ventilate\n\n",
        quantity / best.area, best.pressure, best.air_power, money(best.capital),
        money(best.operating));
    Table t;
    t.column("m2")
        .column("size", Table::Align::left)
        .column("m/s")
        .column("Pa")
        .column("driving")
        .column("power")
        .column("total")
        .column("", Table::Align::left);
    for (double f : {0.6, 0.8, 0.9, 1.0, 1.1, 1.25, 1.5}) {
        auto o = economics::cost(best.area * f, quantity, length, *k, shape, costs);
        t.row({fixed(o.area, 1), dimensions(o.area, shape), fixed(quantity / o.area, 2),
               fixed(o.pressure, 0), money(o.capital), money(o.operating), money(o.total()),
               f == 1.0 ? "cheapest" : ""});
    }
    t.print(io.out);
    return 0;
}

}  // namespace bw::cli
