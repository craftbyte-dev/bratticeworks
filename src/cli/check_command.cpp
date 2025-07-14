#include <algorithm>
#include <format>

#include "bratticeworks/check.hpp"
#include "bratticeworks/json.hpp"
#include "commands.hpp"

namespace bw::cli {

int check_command(Args& args, Streams& io) {
    CheckLimits limits;
    limits.min_velocity = args.number("min-velocity").value_or(limits.min_velocity);
    limits.max_velocity = args.number("max-velocity").value_or(limits.max_velocity);
    limits.min_efficiency =
        args.number("min-efficiency").value_or(limits.min_efficiency * 100.0) / 100.0;
    if (!(limits.min_efficiency >= 0 && limits.min_efficiency < 1)) {
        throw UsageError("--min-efficiency is a percentage below 100");
    }
    if (!(limits.min_velocity >= 0) || !(limits.max_velocity > limits.min_velocity)) {
        throw UsageError("the velocity limits must be at least zero, lowest first");
    }
    auto format = take_format(args);
    if (format == Format::csv) {
        throw UsageError("--csv is not offered here");
    }
    auto files = args.finish(1, 1);
    auto n = load_network(files[0], io);
    auto findings = lint(n);
    bool unsolvable = std::any_of(findings.begin(), findings.end(), [](const Finding& f) {
        return f.level == Finding::Level::problem;
    });
    if (!unsolvable) {
        auto after = check(n, solved(n), limits);
        findings.insert(findings.end(), after.begin(), after.end());
        std::stable_sort(findings.begin(), findings.end(), [](const Finding& a, const Finding& b) {
            return static_cast<int>(a.level) > static_cast<int>(b.level);
        });
    }
    bool serious = std::any_of(findings.begin(), findings.end(),
                               [](const Finding& f) { return f.level != Finding::Level::note; });
    if (format == Format::json) {
        JsonWriter w(io.out);
        w.begin_object()
            .field("generator", generator())
            .field("network", n.name)
            .key("findings")
            .begin_array();
        for (const auto& f : findings) {
            w.begin_object()
                .field("level", level_name(f.level))
                .field("subject", f.subject)
                .field("message", f.message)
                .end_object();
        }
        w.end_array().end_object();
        w.finish();
        return serious ? 3 : 0;
    }
    if (findings.empty()) {
        io.out << "nothing to report\n";
        return 0;
    }
    for (const auto& f : findings) {
        io.out << std::format("{}: {} {}\n", level_name(f.level), f.subject, f.message);
    }
    return serious ? 3 : 0;
}

}  // namespace bw::cli
