#include <format>

#include "bratticeworks/check.hpp"
#include "commands.hpp"

namespace bw::cli {

int check_command(Args& args, Streams& io) {
    CheckLimits limits;
    limits.min_velocity = args.number("min-velocity").value_or(limits.min_velocity);
    limits.max_velocity = args.number("max-velocity").value_or(limits.max_velocity);
    if (!(limits.min_velocity >= 0) || !(limits.max_velocity > limits.min_velocity)) {
        throw UsageError("the velocity limits must be at least zero, lowest first");
    }
    auto files = args.finish(1, 1);
    auto n = load_network(files[0], io);
    auto findings = check(n, solved(n), limits);
    if (findings.empty()) {
        io.out << "nothing to report\n";
        return 0;
    }
    bool serious = false;
    for (const auto& f : findings) {
        io.out << std::format("{}: {} {}\n", level_name(f.level), f.subject, f.message);
        serious = serious || f.level != Finding::Level::note;
    }
    return serious ? 3 : 0;
}

}  // namespace bw::cli
