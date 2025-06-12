#include <algorithm>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/scenario.hpp"
#include "bratticeworks/sensitivity.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int sensitivity_command(Args& args, Streams& io) {
    auto target_id = args.option("target");
    double top = args.number("top").value_or(10.0);
    auto files = args.finish(1, 1);
    if (!target_id) {
        throw UsageError("--target is needed");
    }
    if (!(top >= 1)) {
        throw UsageError("--top must be at least one");
    }
    auto network = load_network(files[0], io);
    auto target = network.find_branch(*target_id);
    if (!target) {
        throw InputError(std::format("no airway '{}' in the network", *target_id));
    }
    auto base = solved(network);
    // Regulators stay at their settings, as they would underground.
    auto frozen = scenario::freeze(network, base);
    std::vector<Influence> ranked;
    try {
        ranked = sensitivity(frozen, *target);
    } catch (const NetworkError& e) {
        throw InputError(e.what());
    }
    io.out << std::format(
        "{} carries {:.2f} m3/s; a 1% rise in each airway's resistance moves it "
        "by\n\n",
        *target_id, base.quantity[*target]);
    Table t;
    t.column("airway", Table::Align::left).column("m3/s").column("% per %");
    auto shown = std::min(ranked.size(), static_cast<std::size_t>(top));
    for (std::size_t i = 0; i < shown; ++i) {
        t.row({id_of(network, ranked[i].branch), fixed(ranked[i].change, 3),
               fixed(ranked[i].elasticity, 3)});
    }
    t.print(io.out);
    return 0;
}

}  // namespace bw::cli
