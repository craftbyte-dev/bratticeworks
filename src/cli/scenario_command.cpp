#include <algorithm>
#include <cmath>
#include <format>
#include <vector>

#include "bratticeworks/check.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/json.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/scenario.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/text.hpp"
#include "commands.hpp"

namespace bw::cli {

namespace {

std::vector<scenario::Change> changes_from(Args& args) {
    std::vector<scenario::Change> out;
    while (auto c = args.option("change")) {
        out.push_back(scenario::parse(*c));
    }
    if (auto file = args.option("changes")) {
        // The lines are views into the text, so the text must outlive the loop.
        const std::string body = text::read_file(*file);
        for (const auto& [number, raw] : text::lines(body)) {
            auto line = text::strip_comment(raw);
            if (line.empty()) {
                continue;
            }
            try {
                out.push_back(scenario::parse(line));
            } catch (const InputError& e) {
                throw InputError(std::format("{}: {}", *file, e.what()), number);
            }
        }
    }
    return out;
}

void print_fans(const Network& before, const Solution& s0, const Network& after, const Solution& s1,
                std::ostream& out) {
    auto d0 = fan_duties(before, s0);
    if (d0.empty()) {
        return;
    }
    auto d1 = fan_duties(after, s1);
    out << "\nfans\n";
    Table t;
    t.column("fan", Table::Align::left)
        .column("m3/s before")
        .column("after")
        .column("Pa before")
        .column("after")
        .column("", Table::Align::left);
    for (const auto& d : d0) {
        const FanDuty* now = nullptr;
        for (const auto& e : d1) {
            if (e.fan == d.fan) {
                now = &e;
            }
        }
        t.row({before.fan(d.fan).name, fixed(d.quantity, 2), now ? fixed(now->quantity, 2) : "-",
               fixed(d.pressure, 0), now ? fixed(now->pressure, 0) : "-",
               now ? (now->stalled ? "stalled" : "") : "stopped"});
    }
    t.print(out);
}

void write_json(const Network& before, const Solution& s0, const Network& after, const Solution& s1,
                std::ostream& out) {
    JsonWriter w(out);
    w.begin_object().field("generator", generator()).field("network", before.name);
    w.key("airways").begin_array();
    for (const auto& d : scenario::compare(before, s0, after, s1)) {
        w.begin_object()
            .field("id", id_of(before, d.branch))
            .field("before", d.before)
            .field("after", d.after)
            .field("relative", d.relative())
            .field("reversed", d.reversed())
            .end_object();
    }
    w.end_array();
    w.key("fans").begin_array();
    auto d1 = fan_duties(after, s1);
    for (const auto& d : fan_duties(before, s0)) {
        w.begin_object().field("name", before.fan(d.fan).name).field("before", d.quantity);
        w.key("after");
        auto now =
            std::find_if(d1.begin(), d1.end(), [&](const FanDuty& e) { return e.fan == d.fan; });
        if (now == d1.end()) {
            w.null();
        } else {
            w.value(now->quantity);
        }
        w.end_object();
    }
    w.end_array();
    w.key("findings").begin_array();
    for (const auto& f : check(after, s1)) {
        w.begin_object()
            .field("level", level_name(f.level))
            .field("subject", f.subject)
            .field("message", f.message)
            .end_object();
    }
    w.end_array().end_object();
    w.finish();
}

}  // namespace

int scenario_command(Args& args, Streams& io) {
    bool all = args.flag("all");
    auto format = take_format(args);
    // A spreadsheet wants every airway, so CSV leaves none out.
    all = all || format == Format::csv;
    double threshold = args.number("threshold").value_or(5.0);
    auto changes = changes_from(args);
    auto files = args.finish(1, 1);
    if (changes.empty()) {
        throw UsageError("give at least one --change or a --changes file");
    }
    if (!(threshold >= 0)) {
        throw UsageError("--threshold cannot be negative");
    }
    auto network = load_network(files[0], io);
    auto base = solved(network);
    auto frozen = scenario::freeze(network, base);
    auto changed = scenario::apply(frozen, changes);
    auto after = solved(changed);
    if (format == Format::json) {
        write_json(network, base, changed, after, io.out);
        return 0;
    }

    Table t;
    t.column("airway", Table::Align::left)
        .column("before")
        .column("after")
        .column("change")
        .column("%")
        .column("", Table::Align::left);
    std::size_t hidden = 0;
    for (const auto& d : scenario::compare(network, base, changed, after)) {
        auto rel = d.relative();
        bool moved = d.reversed() || !rel || std::abs(*rel) * 100.0 >= threshold;
        if (!all && !moved) {
            ++hidden;
            continue;
        }
        std::optional<double> pct;
        if (rel) {
            pct = *rel * 100.0;
        }
        t.row({id_of(network, d.branch), fixed(d.before, 2), fixed(d.after, 2),
               fixed(d.change(), 2), fixed_or_dash(pct, 1), d.reversed() ? "reversed" : ""});
    }
    if (format == Format::csv) {
        t.print_csv(io.out);
        return 0;
    }
    io.out << std::format("{} after {}, with the regulators left as set\n\n",
                          network.name.empty() ? "The network" : network.name,
                          count(changes.size(), "change"));
    t.print(io.out);
    if (hidden > 0) {
        io.out << std::format("  and {} that changed by less than {}%\n", count(hidden, "airway"),
                              fixed(threshold, 0));
    }
    print_fans(network, base, changed, after, io.out);
    auto findings = check(changed, after);
    bool serious = false;
    if (!findings.empty()) {
        io.out << "\nafterwards\n";
        for (const auto& f : findings) {
            io.out << std::format("  {}: {} {}\n", level_name(f.level), f.subject, f.message);
            serious = serious || f.level == Finding::Level::problem;
        }
    }
    return serious ? 3 : 0;
}

}  // namespace bw::cli
