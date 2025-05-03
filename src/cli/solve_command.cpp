#include <cmath>
#include <format>

#include "bratticeworks/json.hpp"
#include "bratticeworks/regulator.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

namespace {

Table airway_table(const Network& n, const Solution& s) {
    Table t;
    t.column("airway", Table::Align::left)
        .column("from", Table::Align::left)
        .column("to", Table::Align::left)
        .column("m3/s")
        .column("m/s")
        .column("Pa")
        .column("Ns2/m8")
        .column("", Table::Align::left);
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        const auto& b = n.branch(i);
        std::string note = b.note;
        if (b.fan) {
            note = "fan " + n.fan(*b.fan).name + (note.empty() ? "" : ", " + note);
        }
        t.row({b.id, n.junction(b.from).name, n.junction(b.to).name, fixed(s.quantity[i], 2),
               fixed_or_dash(velocity(n, s, i), 2), fixed(s.pressure_drop[i], 1),
               fixed(b.resistance, 5), note});
    }
    return t;
}

void print_fans(const Network& n, const Solution& s, std::ostream& out) {
    auto duties = fan_duties(n, s);
    if (duties.empty()) {
        return;
    }
    out << "\nfans\n";
    Table t;
    t.column("fan", Table::Align::left)
        .column("airway", Table::Align::left)
        .column("m3/s")
        .column("Pa")
        .column("air kW")
        .column("shaft kW")
        .column("eff %")
        .column("", Table::Align::left);
    for (const auto& d : duties) {
        std::string state = d.stalled ? "stalled" : d.off_curve ? "off curve" : "";
        std::optional<double> pct;
        if (d.efficiency) {
            pct = *d.efficiency * 100.0;
        }
        t.row({n.fan(d.fan).name, id_of(n, d.branch), fixed(d.quantity, 2), fixed(d.pressure, 0),
               fixed(d.air_power, 1), fixed_or_dash(d.shaft_power, 1), fixed_or_dash(pct, 1),
               state});
    }
    t.print(out);
}

void print_regulators(const Network& n, const Solution& s, std::ostream& out) {
    Table t;
    t.column("airway", Table::Align::left)
        .column("m3/s")
        .column("Pa")
        .column("Ns2/m8")
        .column("opening m2")
        .column("", Table::Align::left);
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        if (!n.branch(i).fixed_quantity) {
            continue;
        }
        double p = s.regulator_pressure[i];
        const auto& area = n.branch(i).area;
        std::string opening = "-";
        if (p > 0 && area) {
            opening = fixed(regulator::opening(p, *area, s.quantity[i], n.density_in(i)), 2);
        }
        t.row({id_of(n, i), fixed(s.quantity[i], 2), fixed(std::abs(p), 1),
               p > 0 ? fixed(regulator_resistance(p, s.quantity[i]), 5) : "-", opening,
               p > 0 ? "regulator" : "booster needed"});
    }
    if (t.rows() > 0) {
        out << "\nfixed quantities\n";
        t.print(out);
    }
}

void print_natural(const Network& n, const Solution& s, std::ostream& out) {
    Table t;
    t.column("mesh closed by", Table::Align::left).column("Pa");
    for (const auto& m : s.meshes) {
        double nvp = natural_ventilation(n, m);
        if (std::abs(nvp) >= 0.05) {
            t.row({id_of(n, m.chord), fixed(nvp, 1)});
        }
    }
    if (t.rows() > 0) {
        out << "\nnatural ventilation\n";
        t.print(out);
    }
}

Table junction_table(const Network& n, const Solution& s) {
    auto p = junction_pressures(n, s);
    Table t;
    t.column("junction", Table::Align::left)
        .column("elevation m")
        .column("Pa")
        .column("", Table::Align::left);
    for (std::size_t j = 0; j < n.junctions().size(); ++j) {
        const auto& jn = n.junction(j);
        t.row({jn.name, fixed(jn.elevation, 1), fixed(p[j], 1), jn.surface ? "surface" : ""});
    }
    return t;
}

void write_json(const Network& n, const Solution& s, std::ostream& out) {
    JsonWriter w(out);
    w.begin_object();
    w.field("network", n.name).field("iterations", s.iterations);
    w.key("airways").begin_array();
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        const auto& b = n.branch(i);
        w.begin_object()
            .field("id", b.id)
            .field("from", n.junction(b.from).name)
            .field("to", n.junction(b.to).name)
            .field("quantity", s.quantity[i])
            .field("velocity", velocity(n, s, i))
            .field("pressure_drop", s.pressure_drop[i])
            .field("resistance", b.resistance);
        w.key("fan");
        if (b.fan) {
            w.value(n.fan(*b.fan).name);
        } else {
            w.null();
        }
        w.field("fixed", b.fixed_quantity);
        w.key("regulator_pressure");
        if (b.fixed_quantity) {
            w.value(s.regulator_pressure[i]);
        } else {
            w.null();
        }
        w.field("note", b.note).end_object();
    }
    w.end_array();
    w.key("fans").begin_array();
    for (const auto& d : fan_duties(n, s)) {
        w.begin_object()
            .field("name", n.fan(d.fan).name)
            .field("airway", id_of(n, d.branch))
            .field("quantity", d.quantity)
            .field("pressure", d.pressure)
            .field("air_power", d.air_power)
            .field("shaft_power", d.shaft_power)
            .field("efficiency", d.efficiency)
            .field("stalled", d.stalled)
            .field("off_curve", d.off_curve)
            .end_object();
    }
    w.end_array();
    auto p = junction_pressures(n, s);
    w.key("junctions").begin_array();
    for (std::size_t j = 0; j < n.junctions().size(); ++j) {
        const auto& jn = n.junction(j);
        w.begin_object()
            .field("name", jn.name)
            .field("elevation", jn.elevation)
            .field("surface", jn.surface)
            .field("pressure", p[j])
            .end_object();
    }
    w.end_array();
    w.key("natural_ventilation").begin_array();
    for (const auto& m : s.meshes) {
        w.begin_object()
            .field("chord", id_of(n, m.chord))
            .field("pressure", natural_ventilation(n, m))
            .end_object();
    }
    w.end_array();
    w.end_object();
    w.finish();
}

}  // namespace

int solve_command(Args& args, Streams& io) {
    bool junctions = args.flag("junctions");
    auto format = take_format(args);
    auto files = args.finish(1, 1);
    auto n = load_network(files[0], io);
    auto s = solved(n);
    if (format == Format::json) {
        write_json(n, s, io.out);
        return 0;
    }
    if (format == Format::csv) {
        (junctions ? junction_table(n, s) : airway_table(n, s)).print_csv(io.out);
        return 0;
    }
    std::string title = n.name.empty() ? "Network" : n.name;
    io.out << std::format("{}: {}, {}, {}; settled in {}\n\n", title,
                          count(n.branches().size(), "airway"),
                          count(n.junctions().size(), "junction"), count(n.fans().size(), "fan"),
                          count(static_cast<std::size_t>(s.iterations), "iteration"));
    airway_table(n, s).print(io.out);
    print_fans(n, s, io.out);
    print_regulators(n, s, io.out);
    print_natural(n, s, io.out);
    if (junctions) {
        io.out << "\njunctions\n";
        junction_table(n, s).print(io.out);
    }
    return 0;
}

}  // namespace bw::cli
