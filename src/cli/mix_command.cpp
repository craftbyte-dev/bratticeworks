#include <format>
#include <vector>

#include "bratticeworks/air.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/text.hpp"
#include "commands.hpp"

namespace bw::cli {

namespace {

/// "60:24.5:19" as a quantity, a dry bulb and a wet bulb.
air::Stream stream(const std::string& s, double pressure) {
    auto parts = text::split(s, ':');
    if (parts.size() != 3) {
        throw UsageError(std::format("a stream is QUANTITY:DRY:WET, as 60:24.5:19, not '{}'", s));
    }
    auto q = text::number(parts[0]);
    auto dry = text::number(parts[1]);
    auto wet = text::number(parts[2]);
    if (!q || !dry || !wet) {
        throw UsageError(std::format("a stream is QUANTITY:DRY:WET in numbers, not '{}'", s));
    }
    return {*q, air::from_psychrometer(pressure, *dry, *wet)};
}

}  // namespace

int mix_command(Args& args, Streams& io) {
    double pressure = args.number("pressure").value_or(101325.0);
    std::vector<air::Stream> streams;
    while (auto s = args.option("stream")) {
        streams.push_back(stream(*s, pressure));
    }
    args.finish(0, 0);
    if (streams.size() < 2) {
        throw UsageError("give at least two --stream options to mix");
    }
    auto m = air::mix(streams);
    double total = 0;
    Table t;
    t.column("m3/s").column("dry C").column("wet C").column("g/kg").column("kJ/kg");
    for (const auto& s : streams) {
        total += s.quantity;
        t.row({fixed(s.quantity, 2), fixed(s.state.dry_bulb, 1), fixed(s.state.wet_bulb, 1),
               fixed(s.state.moisture_content * 1000.0, 2), fixed(s.state.enthalpy / 1000.0, 2)});
    }
    t.row({fixed(total, 2), fixed(m.dry_bulb, 1), fixed(m.wet_bulb, 1),
           fixed(m.moisture_content * 1000.0, 2), fixed(m.enthalpy / 1000.0, 2)});
    t.print(io.out);
    io.out << std::format(
        "\nthe mixed air is {:.1f} C dry and {:.1f} C wet, {:.0f}% humid, at "
        "{:.4f} kg/m3\n",
        m.dry_bulb, m.wet_bulb, m.relative_humidity * 100.0, m.density);
    return 0;
}

}  // namespace bw::cli
