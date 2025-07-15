#include <cmath>
#include <format>

#include "bratticeworks/json.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/survey.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int survey_command(Args& args, Streams& io) {
    bool airways = args.flag("airways");
    auto format = take_format(args);
    if (format == Format::csv && airways) {
        throw UsageError("--airways and --csv cannot be given together");
    }
    double tolerance = args.number("tolerance").value_or(5.0);
    if (!(tolerance > 0)) {
        throw UsageError("--tolerance must be a positive percentage");
    }
    auto files = args.finish(1, 1);
    auto survey = read_survey(files[0] == "-" ? text::read_all(io.in) : text::read_file(files[0]));
    auto reduced = reduce(survey);
    if (format == Format::json) {
        JsonWriter w(io.out);
        w.begin_object()
            .field("generator", generator())
            .field("name", survey.name)
            .field("date", survey.date);
        w.key("legs").begin_array();
        for (const auto& r : reduced) {
            const auto& l = survey.legs[r.leg];
            w.begin_object()
                .field("airway", l.airway)
                .field("from", l.from)
                .field("to", l.to)
                .field("quantity", l.quantity)
                .field("drop", l.frictional_drop)
                .field("density", survey.density_of(l))
                .field("resistance", r.resistance)
                .field("standard_resistance", r.standard_resistance)
                .field("friction_factor", r.friction_factor)
                .field("velocity", r.velocity)
                .end_object();
        }
        w.end_array();
        w.key("balance").begin_array();
        for (const auto& b : balance(survey)) {
            w.begin_object()
                .field("station", b.station)
                .field("in", b.in)
                .field("out", b.out)
                .field("relative", b.relative())
                .end_object();
        }
        w.end_array().end_object();
        w.finish();
        return 0;
    }
    if (airways) {
        // Ready to paste into the [airways] section of a network file.
        for (const auto& r : reduced) {
            const auto& l = survey.legs[r.leg];
            std::string line = std::format("{} {} {} r={}", l.airway, l.from, l.to,
                                           fixed(r.standard_resistance, 6));
            if (l.section) {
                line += " section=\"" + section_text(*l.section) + "\"";
            }
            io.out << line << '\n';
        }
        return 0;
    }
    Table t;
    t.column("airway", Table::Align::left)
        .column("from", Table::Align::left)
        .column("to", Table::Align::left)
        .column("m3/s")
        .column("Pa")
        .column("kg/m3")
        .column("Ns2/m8")
        .column("at 1.2")
        .column("k")
        .column("m/s");
    for (const auto& r : reduced) {
        const auto& l = survey.legs[r.leg];
        t.row({l.airway, l.from, l.to, fixed(l.quantity, 2), fixed(l.frictional_drop, 1),
               fixed(survey.density_of(l), 3), fixed(r.resistance, 5),
               fixed(r.standard_resistance, 5), fixed_or_dash(r.friction_factor, 4),
               fixed_or_dash(r.velocity, 2)});
    }
    if (format == Format::csv) {
        // One row a leg, ready for a spreadsheet; the balances are a summary, not data.
        t.print_csv(io.out);
        return 0;
    }
    if (!survey.name.empty()) {
        io.out << survey.name << (survey.date.empty() ? "" : ", " + survey.date) << "\n\n";
    }
    t.print(io.out);
    auto balances = balance(survey);
    if (balances.empty()) {
        return 0;
    }
    io.out << "\nbalance at stations\n";
    Table b;
    b.column("station", Table::Align::left)
        .column("in")
        .column("out")
        .column("error")
        .column("%")
        .column("", Table::Align::left);
    bool out_of_tolerance = false;
    for (const auto& s : balances) {
        double pct = s.relative() * 100.0;
        bool bad = std::abs(pct) > tolerance;
        out_of_tolerance = out_of_tolerance || bad;
        b.row({s.station, fixed(s.in, 2), fixed(s.out, 2), fixed(s.error(), 2), fixed(pct, 1),
               bad ? "check the quantities" : ""});
    }
    b.print(io.out);
    return out_of_tolerance ? 3 : 0;
}

}  // namespace bw::cli
