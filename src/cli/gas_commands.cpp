#include <format>
#include <vector>

#include "bratticeworks/gas.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/text.hpp"
#include "commands.hpp"

namespace bw::cli {

int methane_command(Args& args, Streams& io) {
    double emission = required(args, "emission");
    double limit = args.number("limit").value_or(1.0);
    double intake = args.number("intake").value_or(0.0);
    auto width = args.number("width");
    auto velocity = args.number("velocity");
    args.finish(0, 0);
    if (width.has_value() != velocity.has_value()) {
        throw UsageError("--width and --velocity go together");
    }
    double q = gas::dilution_quantity(emission, limit / 100.0, intake / 100.0);
    io.out << std::format("{:.3f} m3/s of methane held to {:.2f}% needs {:.2f} m3/s of air\n",
                          emission, limit, q);
    if (width) {
        double layering = gas::layering_number(*velocity, emission, *width);
        std::string verdict = layering < 2.5   ? "the gas will lie in a layer along the roof"
                              : layering < 5.0 ? "layers may form where the air slows"
                                               : "the air mixes the gas away";
        io.out << std::format(
            "at {:.2f} m/s over a {:.1f} m roof the layering number is {:.2f}: "
            "{}\n",
            *velocity, *width, layering, verdict);
        io.out << std::format("a layering number of 5 needs {:.2f} m/s\n",
                              gas::layering_velocity(5.0, emission, *width));
        return layering < 2.5 ? 3 : 0;
    }
    return 0;
}

int diesel_command(Args& args, Streams& io) {
    double per_kw = args.number("per-kw").value_or(0.06);
    bool weighted = args.flag("weighted");
    auto words = args.finish(1, 100);
    std::vector<double> ratings;
    for (const auto& w : words) {
        auto v = text::number(w);
        if (!v) {
            throw UsageError(std::format("an engine rating is a number of kW, not '{}'", w));
        }
        ratings.push_back(*v);
    }
    auto rule = weighted ? gas::Fleet::weighted : gas::Fleet::sum;
    double q = gas::diesel_quantity(ratings, per_kw, rule);
    io.out << std::format(
        "{} engines need {:.2f} m3/s at {:.3f} m3/s per kW{}\n", ratings.size(), q, per_kw,
        weighted ? ", the largest in full, the next at 75% and the rest at 50%" : "");
    return 0;
}

int fumes_command(Args& args, Streams& io) {
    double volume = required(args, "volume");
    double quantity = required(args, "quantity");
    double start = required(args, "start");
    double target = required(args, "target");
    double step = args.number("every").value_or(5.0);
    args.finish(0, 0);
    if (!(step > 0)) {
        throw UsageError("--every must be a positive number of minutes");
    }
    double seconds = gas::clearance_time(start * 1e-6, target * 1e-6, volume, quantity);
    io.out << std::format("{:.0f} ppm clears to {:.0f} ppm in {:.1f} minutes\n\n", start, target,
                          seconds / 60.0);
    Table t;
    t.column("minutes").column("ppm");
    for (double m = 0; m * 60.0 < seconds; m += step) {
        t.row({fixed(m, 0), fixed(gas::fumes_after(start, volume, quantity, m * 60.0), 1)});
    }
    t.row({fixed(seconds / 60.0, 1), fixed(target, 1)});
    t.print(io.out);
    return 0;
}

}  // namespace bw::cli
