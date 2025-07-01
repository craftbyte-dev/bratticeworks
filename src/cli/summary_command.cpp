#include <format>
#include <string>

#include "bratticeworks/summary.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int summary_command(Args& args, Streams& io) {
    auto files = args.finish(1, 1);
    auto n = load_network(files[0], io);
    auto s = solved(n);
    auto sum = summarise(n, s);
    io.out << (n.name.empty() ? "The network" : n.name) << '\n';
    auto line = [&](const std::string& label, const std::string& value) {
        io.out << std::format("  {:<30}{}\n", label, value);
    };
    line("airways", std::format("{}, {} m long where known", sum.airways, fixed(sum.length, 0)));
    line("junctions", std::to_string(sum.junctions));
    line("fans", std::to_string(sum.fans));
    line("intake from the surface", fixed(sum.intake, 2) + " m3/s");
    line("air power from the fans", fixed(sum.fan_air_power, 1) + " kW");
    if (sum.fan_shaft_power) {
        line("power at the fan shafts", fixed(*sum.fan_shaft_power, 1) + " kW");
    }
    line("lost in the airways", fixed(sum.friction_power, 1) + " kW");
    line("thrown away at regulators",
         std::format("{} kW at {}", fixed(sum.regulator_power, 1),
                     count(static_cast<std::size_t>(sum.regulators), "regulator")));
    if (sum.boosters_needed > 0) {
        line("boosters needed", std::to_string(sum.boosters_needed));
    }
    if (sum.mine_resistance) {
        line("mine resistance", fixed(*sum.mine_resistance, 5) + " Ns2/m8");
        line("equivalent orifice", fixed(*sum.equivalent_orifice, 2) + " m2");
    }
    return 0;
}

}  // namespace bw::cli
