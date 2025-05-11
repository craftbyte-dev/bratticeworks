#include <format>

#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int fan_command(Args& args, Streams& io) {
    auto resistance = args.number("resistance");
    auto speed = args.number("speed");
    auto density = args.number("density");
    auto in_series = args.option("series");
    auto in_parallel = args.option("parallel");
    auto files = args.finish(1, 1);
    if (in_series && in_parallel) {
        throw UsageError("--series and --parallel cannot be given together");
    }
    if (resistance && !(*resistance >= 0)) {
        throw UsageError("--resistance cannot be negative");
    }
    if ((speed && !(*speed > 0)) || (density && !(*density > 0))) {
        throw UsageError("--speed and --density must be positive");
    }
    auto curve = load_fan(files[0], io);
    if (in_series || in_parallel) {
        auto other = load_fan(in_series ? *in_series : *in_parallel, io);
        curve = in_series ? series(curve, other) : parallel(curve, other);
        io.out << (in_series ? "two fans in series, " : "two fans in parallel, ");
    }
    if (speed || density) {
        curve = curve.scaled(speed.value_or(1.0), density.value_or(curve.density()));
    }
    io.out << std::format("fitted to {} points within {:.1f} Pa; stall at {:.2f} m3/s, {:.0f} Pa\n",
                          curve.points().size(), curve.rms_error(), curve.stall_quantity(),
                          curve.pressure(curve.stall_quantity()));
    if (speed || density) {
        io.out << std::format("scaled to {:.3f} of the rated speed at {:.3f} kg/m3\n",
                              curve.speed_ratio(), curve.density());
    }
    io.out << '\n';
    Table t;
    t.column("m3/s").column("Pa").column("shaft kW").column("eff %");
    const int steps = 10;
    double lo = curve.min_quantity();
    double hi = curve.max_quantity();
    for (int i = 0; i <= steps; ++i) {
        double q = lo + (hi - lo) * i / steps;
        t.row({fixed(q, 2), fixed(curve.pressure(q), 0), fixed_or_dash(curve.power(q), 1),
               percent(curve.efficiency(q))});
    }
    t.print(io.out);
    if (resistance) {
        io.out << '\n';
        auto q = curve.operating_point(*resistance);
        if (!q) {
            io.out << std::format(
                "the fan cannot meet {:.5f} Ns2/m8 on the stable side of its "
                "curve\n",
                *resistance);
            return 3;
        }
        io.out << std::format("against {:.5f} Ns2/m8 the fan runs at {:.2f} m3/s and {:.0f} Pa",
                              *resistance, *q, curve.pressure(*q));
        if (auto p = curve.power(*q)) {
            io.out << std::format(", {:.1f} kW at {}% efficiency", *p,
                                  percent(curve.efficiency(*q)));
        }
        io.out << '\n';
    }
    return 0;
}

}  // namespace bw::cli
