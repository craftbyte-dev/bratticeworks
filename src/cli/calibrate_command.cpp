#include <cmath>
#include <format>
#include <fstream>

#include "bratticeworks/calibrate.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/network_writer.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int calibrate_command(Args& args, Streams& io) {
    auto write = args.option("write");
    auto files = args.finish(2, 2);
    if (files[0] == "-" && files[1] == "-") {
        throw UsageError("only one of the network and the survey can come from standard input");
    }
    auto network = load_network(files[0], io);
    auto survey = read_survey(files[1] == "-" ? text::read_all(io.in) : text::read_file(files[1]));
    auto c = calibrate(network, survey);
    if (write) {
        std::ofstream file(*write, std::ios::binary);
        if (!file) {
            throw InputError("cannot write " + *write);
        }
        write_network(c.network, file);
    }
    io.out << std::format("{} of {} matched an airway of the network\n\n", c.changed.size(),
                          count(survey.legs.size(), "survey leg"));
    Table t;
    t.column("airway", Table::Align::left)
        .column("model Ns2/m8")
        .column("surveyed")
        .column("ratio");
    for (const auto& r : c.changed) {
        t.row(
            {id_of(network, r.branch), fixed(r.before, 5), fixed(r.after, 5), fixed(r.ratio(), 2)});
    }
    t.print(io.out);
    for (auto leg : c.unmatched) {
        const auto& l = survey.legs[leg];
        io.out << std::format("  leg {} from {} to {} matches no airway of the network\n", l.airway,
                              l.from, l.to);
    }
    // How the calibrated model's air compares with what was measured.
    auto s = solved(c.network);
    io.out << "\ncalibrated model against the survey\n";
    Table q;
    q.column("airway", Table::Align::left).column("measured").column("model").column("%");
    for (const auto& r : c.changed) {
        double measured = std::abs(survey.legs[r.leg].quantity);
        double model = std::abs(s.quantity[r.branch]);
        q.row({id_of(network, r.branch), fixed(measured, 2), fixed(model, 2),
               fixed((model - measured) / measured * 100.0, 1)});
    }
    q.print(io.out);
    return 0;
}

}  // namespace bw::cli
