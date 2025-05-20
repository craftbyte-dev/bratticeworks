#include <format>
#include <string>
#include <vector>

#include "bratticeworks/air.hpp"
#include "bratticeworks/column.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

namespace {

/// Lines of a label, a figure and its unit, the figures lined up.
class Pairs {
  public:
    void row(std::string label, std::string value, std::string unit) {
        rows_.push_back({std::move(label), std::move(value), std::move(unit)});
    }

    void print(std::ostream& out) const {
        for (const auto& [label, value, unit] : rows_) {
            out << std::format("  {:<28}{:>10}  {}\n", label, value, unit);
        }
    }

  private:
    struct Row {
        std::string label, value, unit;
    };
    std::vector<Row> rows_;
};

void print_state(const air::State& s, std::ostream& out) {
    Pairs t;
    t.row("barometric pressure", fixed(s.pressure, 0), "Pa");
    t.row("dry bulb", fixed(s.dry_bulb, 1), "C");
    t.row("wet bulb", fixed(s.wet_bulb, 1), "C");
    t.row("dew point", fixed(s.dew_point, 1), "C");
    t.row("relative humidity", fixed(s.relative_humidity * 100.0, 1), "%");
    t.row("vapour pressure", fixed(s.vapour_pressure, 0), "Pa");
    t.row("moisture content", fixed(s.moisture_content * 1000.0, 2), "g/kg");
    t.row("density", fixed(s.density, 4), "kg/m3");
    t.row("enthalpy", fixed(s.enthalpy / 1000.0, 2), "kJ/kg");
    t.print(out);
}

}  // namespace

int air_command(Args& args, Streams& io) {
    double pressure = args.number("pressure").value_or(101325.0);
    double dry = required(args, "dry");
    auto wet = args.number("wet");
    auto humidity = args.number("humidity");
    auto depth = args.number("depth");
    auto bottom = args.number("bottom-dry");
    auto gradient = args.number("gradient");
    double surface_rock = args.number("surface-rock").value_or(dry);
    args.finish(0, 0);
    if (wet && humidity) {
        throw UsageError("give the wet bulb or the humidity, not both");
    }
    if ((bottom || gradient) && !depth) {
        throw UsageError("--bottom-dry and --gradient need a --depth");
    }
    auto state = wet        ? air::from_psychrometer(pressure, dry, *wet)
                 : humidity ? air::from_humidity(pressure, dry, *humidity / 100.0)
                            : air::from_humidity(pressure, dry, 0.0);
    print_state(state, io.out);
    if (!depth) {
        return 0;
    }
    auto c = bottom ? column::measured(pressure, dry, *bottom, *depth)
                    : column::adiabatic(pressure, dry, *depth);
    io.out << std::format("\n{} m down a shaft{}\n", fixed(*depth, 0),
                          bottom ? "" : ", compressed without heat from the walls");
    Pairs t;
    t.row("pressure at the foot", fixed(c.bottom_pressure, 0), "Pa");
    t.row("dry bulb at the foot", fixed(c.bottom_temperature, 1), "C");
    t.row("mean density of the column", fixed(c.mean_density, 4), "kg/m3");
    if (gradient) {
        t.row("virgin rock at the foot",
              fixed(column::rock_temperature(surface_rock, *gradient, *depth), 1), "C");
    }
    t.print(io.out);
    return 0;
}

}  // namespace bw::cli
