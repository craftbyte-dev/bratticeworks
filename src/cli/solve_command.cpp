#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/json.hpp"
#include "bratticeworks/regulator.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/units.hpp"
#include "commands.hpp"

namespace bw::cli {

namespace {

/// How the text tables print their figures.
struct Display {
    bool imperial = false;
    std::string quantity_unit() const { return imperial ? "kcfm" : "m3/s"; }
    std::string velocity_unit() const { return imperial ? "fpm" : "m/s"; }
    std::string pressure_unit() const { return imperial ? "in.wg" : "Pa"; }
    std::string resistance_unit() const { return imperial ? "P.U." : "Ns2/m8"; }
    std::string q(double v) const {
        return imperial ? fixed(units::cubic_feet_per_minute(v) / 1000.0, 1) : fixed(v, 2);
    }
    std::string v(const std::optional<double>& x) const {
        if (!x) {
            return "-";
        }
        return imperial ? fixed(units::feet_per_minute(*x), 0) : fixed(*x, 2);
    }
    std::string p(double x, int metric_decimals = 1) const {
        return imperial ? fixed(units::inches_of_water(x), 2) : fixed(x, metric_decimals);
    }
    std::string r(double x) const {
        // Practical units run to the fifth decimal place for an ordinary airway.
        return imperial ? fixed(units::practical_units(x), 7) : fixed(x, 5);
    }
    std::string length(double x) const { return imperial ? fixed(units::feet(x), 0) : fixed(x, 1); }
    std::string area(double x) const {
        return imperial ? fixed(units::square_feet(x), 1) : fixed(x, 2);
    }
    std::string power(const std::optional<double>& x) const {
        if (!x) {
            return "-";
        }
        return imperial ? fixed(units::horsepower(*x), 0) : fixed(*x, 1);
    }
    std::string power_unit() const { return imperial ? "hp" : "kW"; }
};

Table airway_table(const Network& n, const Solution& s, const Display& d = {}) {
    Table t;
    t.column("airway", Table::Align::left)
        .column("from", Table::Align::left)
        .column("to", Table::Align::left)
        .column(d.quantity_unit())
        .column(d.velocity_unit())
        .column(d.pressure_unit())
        .column(d.resistance_unit())
        .column("", Table::Align::left);
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        const auto& b = n.branch(i);
        std::string note = b.note;
        if (b.fan) {
            note = "fan " + n.fan(*b.fan).name + (note.empty() ? "" : ", " + note);
        }
        t.row({b.id, n.junction(b.from).name, n.junction(b.to).name, d.q(s.quantity[i]),
               d.v(velocity(n, s, i)), d.p(s.pressure_drop[i]), d.r(b.resistance), note});
    }
    return t;
}

void print_fans(const Network& n, const Solution& s, std::ostream& out, const Display& u) {
    auto duties = fan_duties(n, s);
    if (duties.empty()) {
        return;
    }
    out << "\nfans\n";
    Table t;
    t.column("fan", Table::Align::left)
        .column("airway", Table::Align::left)
        .column(u.quantity_unit())
        .column(u.pressure_unit())
        .column("air " + u.power_unit())
        .column("shaft " + u.power_unit())
        .column("eff %")
        .column("", Table::Align::left);
    for (const auto& d : duties) {
        std::string state = d.stalled ? "stalled" : d.off_curve ? "off curve" : "";
        std::optional<double> pct;
        if (d.efficiency) {
            pct = *d.efficiency * 100.0;
        }
        t.row({n.fan(d.fan).name, id_of(n, d.branch), u.q(d.quantity), u.p(d.pressure, 0),
               u.power(d.air_power), u.power(d.shaft_power), fixed_or_dash(pct, 1), state});
    }
    t.print(out);
}

void print_regulators(const Network& n, const Solution& s, std::ostream& out, const Display& u) {
    Table t;
    t.column("airway", Table::Align::left)
        .column(u.quantity_unit())
        .column(u.pressure_unit())
        .column(u.resistance_unit())
        .column(u.imperial ? "opening ft2" : "opening m2")
        .column("", Table::Align::left);
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        if (!n.branch(i).fixed_quantity) {
            continue;
        }
        double p = s.regulator_pressure[i];
        const auto& area = n.branch(i).area;
        std::string opening = "-";
        if (p > 0 && area) {
            opening = u.area(regulator::opening(p, *area, s.quantity[i], n.density_in(i)));
        }
        t.row({id_of(n, i), u.q(s.quantity[i]), u.p(std::abs(p)),
               p > 0 ? u.r(regulator_resistance(p, s.quantity[i])) : "-", opening,
               p > 0 ? "regulator" : "booster needed"});
    }
    if (t.rows() > 0) {
        out << "\nfixed quantities\n";
        t.print(out);
    }
}

void print_natural(const Network& n, const Solution& s, std::ostream& out, const Display& u) {
    Table t;
    t.column("mesh closed by", Table::Align::left).column(u.pressure_unit());
    for (const auto& m : s.meshes) {
        double nvp = natural_ventilation(n, m);
        if (std::abs(nvp) >= 0.05) {
            t.row({id_of(n, m.chord), u.p(nvp)});
        }
    }
    if (t.rows() > 0) {
        out << "\nnatural ventilation\n";
        t.print(out);
    }
}

/// Each mesh the solver worked round: the airways in order, which way each is walked, and how
/// closely its pressures balance.
void print_meshes(const Network& n, const Solution& s, std::ostream& out, const Display& u) {
    out << "\nmeshes\n";
    for (std::size_t i = 0; i < s.meshes.size(); ++i) {
        const auto& m = s.meshes[i];
        double residual = 0;
        std::string walk;
        for (const auto& mb : m.branches) {
            // A regulator takes up pressure as the airway's own resistance does.
            residual += mb.sign * (s.pressure_drop[mb.branch] + s.regulator_pressure[mb.branch] -
                                   s.fan_pressure[mb.branch] - s.natural_pressure[mb.branch]);
            walk += (walk.empty() ? "" : " ") + std::string(mb.sign > 0 ? "+" : "-") +
                    n.branch(mb.branch).id;
        }
        out << std::format("  {:>3}  closed by {}{}, out by {} {}\n", i + 1, id_of(n, m.chord),
                           n.branch(m.chord).fixed_quantity ? " (fixed)" : "",
                           u.p(std::abs(residual), 3), u.pressure_unit());
        out << "       " << walk << '\n';
    }
}

Table junction_table(const Network& n, const Solution& s, const Display& u = {}) {
    auto p = junction_pressures(n, s);
    Table t;
    t.column("junction", Table::Align::left)
        .column(u.imperial ? "elevation ft" : "elevation m")
        .column(u.pressure_unit())
        .column("", Table::Align::left);
    for (std::size_t j = 0; j < n.junctions().size(); ++j) {
        const auto& jn = n.junction(j);
        t.row({jn.name, u.length(jn.elevation), u.p(p[j]), jn.surface ? "surface" : ""});
    }
    return t;
}

void write_json(const Network& n, const Solution& s, std::ostream& out) {
    JsonWriter w(out);
    w.begin_object();
    w.field("generator", generator()).field("network", n.name).field("iterations", s.iterations);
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
    bool meshes = args.flag("meshes");
    SolveOptions options;
    if (args.flag("newton")) {
        options.method = Method::newton;
    }
    Display display;
    display.imperial = args.flag("imperial");
    auto format = take_format(args);
    if (display.imperial && format != Format::text) {
        throw UsageError("--imperial is for the printed tables; JSON and CSV stay metric");
    }
    auto files = args.finish(1, 1);
    auto n = load_network(files[0], io);
    Solution s;
    try {
        s = solve(n, options);
    } catch (const NetworkError& e) {
        throw InputError(e.what());
    }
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
    airway_table(n, s, display).print(io.out);
    print_fans(n, s, io.out, display);
    print_regulators(n, s, io.out, display);
    print_natural(n, s, io.out, display);
    if (junctions) {
        io.out << "\njunctions\n";
        junction_table(n, s, display).print(io.out);
    }
    if (meshes) {
        print_meshes(n, s, io.out, display);
    }
    return 0;
}

}  // namespace bw::cli
