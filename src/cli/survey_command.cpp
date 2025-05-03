#include <cmath>
#include <format>

#include "bratticeworks/lines.hpp"
#include "bratticeworks/survey.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int survey_command(Args& args, Streams& io) {
    bool airways = args.flag("airways");
    double tolerance = args.number("tolerance").value_or(5.0);
    if (!(tolerance > 0)) {
        throw UsageError("--tolerance must be a positive percentage");
    }
    auto files = args.finish(1, 1);
    auto survey = read_survey(files[0] == "-" ? text::read_all(io.in) : text::read_file(files[0]));
    auto reduced = reduce(survey);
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
    if (!survey.name.empty()) {
        io.out << survey.name << (survey.date.empty() ? "" : ", " + survey.date) << "\n\n";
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
