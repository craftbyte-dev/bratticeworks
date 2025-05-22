#include <cmath>
#include <format>
#include <string>

#include "bratticeworks/ladder.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int ladder_command(Args& args, Streams& io) {
    ladder::Ladder l;
    double crosscuts = required(args, "crosscuts");
    l.intake = required(args, "intake");
    l.return_side = required(args, "return");
    l.stopping = required(args, "stopping");
    l.face = required(args, "face");
    double quantity = required(args, "quantity");
    bool every = args.flag("all");
    args.finish(0, 0);
    if (crosscuts != std::floor(crosscuts)) {
        throw UsageError("--crosscuts takes a whole number");
    }
    l.crosscuts = static_cast<int>(crosscuts);
    auto r = ladder::solve(l, quantity);
    io.out << std::format(
        "{:.2f} m3/s at the face needs {:.2f} m3/s at the mouth and {:.0f} Pa "
        "across it; {:.1f}% reaches the face\n",
        r.face_quantity, r.mouth_quantity, r.mouth_difference, r.efficiency() * 100.0);
    if (r.crosscuts.empty()) {
        return 0;
    }
    io.out << '\n';
    Table t;
    t.column("crosscut").column("Pa across").column("leak m3/s").column("intake m3/s");
    std::size_t n = r.crosscuts.size();
    for (std::size_t i = 0; i < n; ++i) {
        // The face end, every fifth crosscut and the mouth end unless every one is asked for.
        if (every || i == 0 || i + 1 == n || (i + 1) % 5 == 0) {
            const auto& c = r.crosscuts[i];
            t.row({std::to_string(c.number), fixed(c.difference, 0), fixed(c.leakage, 2),
                   fixed(c.intake_quantity, 2)});
        }
    }
    t.print(io.out);
    return 0;
}

}  // namespace bw::cli
