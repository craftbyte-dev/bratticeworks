#include "bratticeworks/cli.hpp"

#include <array>
#include <cmath>
#include <format>
#include <string_view>

#include "args.hpp"
#include "bratticeworks/check.hpp"
#include "bratticeworks/duct.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/gas.hpp"
#include "bratticeworks/json.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/network_reader.hpp"
#include "bratticeworks/regulator.hpp"
#include "bratticeworks/results.hpp"
#include "bratticeworks/solver.hpp"
#include "bratticeworks/survey.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/text.hpp"
#include "bratticeworks/version.hpp"

namespace bw::cli {

namespace {

struct Streams {
    std::istream& in;
    std::ostream& out;
};

struct Command {
    std::string_view name;
    std::string_view summary;
    std::string_view usage;
    std::string_view details;
    int (*run)(Args&, Streams&);
};

/// How a command writes its results.
enum class Format { text, json, csv };

/// Takes --json or --csv from the command line; asking for both is a usage error.
Format take_format(Args& args) {
    bool json = args.flag("json");
    bool csv = args.flag("csv");
    if (json && csv) {
        throw UsageError("--json and --csv cannot be given together");
    }
    return json ? Format::json : csv ? Format::csv : Format::text;
}

Network load_network(const std::string& path, Streams& io) {
    if (path == "-") {
        return read_network(text::read_all(io.in));
    }
    return read_network_file(path);
}

/// "1 fan", "2 fans".
std::string count(std::size_t n, std::string_view noun) {
    return std::format("{} {}{}", n, noun, n == 1 ? "" : "s");
}

std::string id_of(const Network& n, std::size_t branch) {
    return n.branch(branch).id;
}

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

Solution solved(const Network& n) {
    try {
        return solve(n);
    } catch (const NetworkError& e) {
        throw InputError(e.what());
    }
}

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

FanCurve load_fan(const std::string& path, Streams& io) {
    return read_fan_curve(path == "-" ? text::read_all(io.in) : text::read_file(path));
}

std::string percent(const std::optional<double>& e) {
    return e ? fixed(*e * 100.0, 1) : "-";
}

int fan_command(Args& args, Streams& io) {
    auto resistance = args.number("resistance");
    auto speed = args.number("speed");
    auto density = args.number("density");
    auto files = args.finish(1, 1);
    if (resistance && !(*resistance >= 0)) {
        throw UsageError("--resistance cannot be negative");
    }
    if ((speed && !(*speed > 0)) || (density && !(*density > 0))) {
        throw UsageError("--speed and --density must be positive");
    }
    auto curve = load_fan(files[0], io);
    if (speed || density) {
        curve = curve.scaled(speed.value_or(1.0), density.value_or(curve.density()));
    }
    io.out << std::format("fitted to {} points within {:.1f} Pa; stall at {:.2f} m3/s, {:.0f} Pa\n",
                          curve.points().size(), curve.rms_error(), curve.stall_quantity(),
                          curve.pressure(curve.stall_quantity()));
    if (speed || density) {
        io.out << std::format("scaled to {:.3f} of the rated speed at {:.3f} kg/m3\n",
                              curve.speed_ratio(), curve.density());
    }
    io.out << '\n';
    Table t;
    t.column("m3/s").column("Pa").column("shaft kW").column("eff %");
    const int steps = 10;
    double lo = curve.min_quantity();
    double hi = curve.max_quantity();
    for (int i = 0; i <= steps; ++i) {
        double q = lo + (hi - lo) * i / steps;
        t.row({fixed(q, 2), fixed(curve.pressure(q), 0), fixed_or_dash(curve.power(q), 1),
               percent(curve.efficiency(q))});
    }
    t.print(io.out);
    if (resistance) {
        io.out << '\n';
        auto q = curve.operating_point(*resistance);
        if (!q) {
            io.out << std::format(
                "the fan cannot meet {:.5f} Ns2/m8 on the stable side of its "
                "curve\n",
                *resistance);
            return 3;
        }
        io.out << std::format("against {:.5f} Ns2/m8 the fan runs at {:.2f} m3/s and {:.0f} Pa",
                              *resistance, *q, curve.pressure(*q));
        if (auto p = curve.power(*q)) {
            io.out << std::format(", {:.1f} kW at {}% efficiency", *p,
                                  percent(curve.efficiency(*q)));
        }
        io.out << '\n';
    }
    return 0;
}

std::string section_text(const airway::Section& s) {
    return std::format("area {} per {}", fixed(s.area, 3), fixed(s.perimeter, 3));
}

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

/// A number option the command cannot do without.
double required(Args& args, std::string_view name) {
    auto v = args.number(name);
    if (!v) {
        throw UsageError(std::format("--{} is needed", name));
    }
    return *v;
}

int duct_command(Args& args, Streams& io) {
    duct::Duct d;
    d.length = required(args, "length");
    d.diameter = required(args, "diameter");
    d.friction_factor = args.number("k").value_or(d.friction_factor);
    d.joint_spacing = args.number("joints").value_or(d.joint_spacing);
    d.leakage = args.number("leakage").value_or(d.leakage);
    d.density = args.number("density").value_or(d.density);
    auto face = args.number("face");
    auto fan_file = args.option("fan");
    double every = args.number("every").value_or(50.0);
    args.finish(0, 0);
    if (face.has_value() == fan_file.has_value()) {
        throw UsageError("give either --face or --fan");
    }
    if (!(every > 0)) {
        throw UsageError("--every must be a positive number of metres");
    }
    auto duty = face ? duct::for_face(d, *face) : duct::with_fan(d, load_fan(*fan_file, io));
    io.out << std::format(
        "{:.0f} m of {:.2f} m duct: the fan passes {:.2f} m3/s at {:.0f} Pa and "
        "{:.2f} m3/s reaches the face, {:.1f}% of it\n\n",
        d.length, d.diameter, duty.fan_quantity, duty.fan_pressure, duty.face_quantity,
        duty.efficiency() * 100.0);
    Table t;
    t.column("m from fan").column("m3/s").column("Pa");
    double next = 0;
    for (std::size_t i = 0; i < duty.stations.size(); ++i) {
        const auto& s = duty.stations[i];
        if (s.distance + 1e-9 >= next || i + 1 == duty.stations.size()) {
            t.row({fixed(s.distance, 0), fixed(s.quantity, 2), fixed(s.pressure, 0)});
            next = s.distance + every;
        }
    }
    t.print(io.out);
    return 0;
}

int methane_command(Args& args, Streams& io) {
    double emission = required(args, "emission");
    double limit = args.number("limit").value_or(1.0);
    double intake = args.number("intake").value_or(0.0);
    auto width = args.number("width");
    auto velocity = args.number("velocity");
    args.finish(0, 0);
    if (width.has_value() != velocity.has_value()) {
        throw UsageError("--width and --velocity go together");
    }
    double q = gas::dilution_quantity(emission, limit / 100.0, intake / 100.0);
    io.out << std::format("{:.3f} m3/s of methane held to {:.2f}% needs {:.2f} m3/s of air\n",
                          emission, limit, q);
    if (width) {
        double layering = gas::layering_number(*velocity, emission, *width);
        std::string verdict = layering < 2.5   ? "the gas will lie in a layer along the roof"
                              : layering < 5.0 ? "layers may form where the air slows"
                                               : "the air mixes the gas away";
        io.out << std::format(
            "at {:.2f} m/s over a {:.1f} m roof the layering number is {:.2f}: "
            "{}\n",
            *velocity, *width, layering, verdict);
        io.out << std::format("a layering number of 5 needs {:.2f} m/s\n",
                              gas::layering_velocity(5.0, emission, *width));
        return layering < 2.5 ? 3 : 0;
    }
    return 0;
}

int diesel_command(Args& args, Streams& io) {
    double per_kw = args.number("per-kw").value_or(0.06);
    bool weighted = args.flag("weighted");
    auto words = args.finish(1, 100);
    std::vector<double> ratings;
    for (const auto& w : words) {
        auto v = text::number(w);
        if (!v) {
            throw UsageError(std::format("an engine rating is a number of kW, not '{}'", w));
        }
        ratings.push_back(*v);
    }
    auto rule = weighted ? gas::Fleet::weighted : gas::Fleet::sum;
    double q = gas::diesel_quantity(ratings, per_kw, rule);
    io.out << std::format(
        "{} engines need {:.2f} m3/s at {:.3f} m3/s per kW{}\n", ratings.size(), q, per_kw,
        weighted ? ", the largest in full, the next at 75% and the rest at 50%" : "");
    return 0;
}

int fumes_command(Args& args, Streams& io) {
    double volume = required(args, "volume");
    double quantity = required(args, "quantity");
    double start = required(args, "start");
    double target = required(args, "target");
    double step = args.number("every").value_or(5.0);
    args.finish(0, 0);
    if (!(step > 0)) {
        throw UsageError("--every must be a positive number of minutes");
    }
    double seconds = gas::clearance_time(start * 1e-6, target * 1e-6, volume, quantity);
    io.out << std::format("{:.0f} ppm clears to {:.0f} ppm in {:.1f} minutes\n\n", start, target,
                          seconds / 60.0);
    Table t;
    t.column("minutes").column("ppm");
    for (double m = 0; m * 60.0 < seconds; m += step) {
        t.row({fixed(m, 0), fixed(gas::fumes_after(start, volume, quantity, m * 60.0), 1)});
    }
    t.row({fixed(seconds / 60.0, 1), fixed(target, 1)});
    t.print(io.out);
    return 0;
}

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

constexpr std::array<Command, 8> commands{{
    {"check", "look over a solved network for trouble",
     "bratticeworks check [--min-velocity M/S] [--max-velocity M/S] NETWORK",
     "Solves the network and reports airways too slow or too fast, airways that carry almost\n"
     "nothing or run backwards, dead ends, fans stalled or off their curves, fixed quantities\n"
     "that need a booster, and air recirculating round a loop that never reaches the surface.\n"
     "Exits with 3 when there is a warning or a problem and 1 when the network cannot be\n"
     "read or solved.\n\n"
     "  --min-velocity M/S   slowest air allowed where an airway's area is known; 0.25\n"
     "  --max-velocity M/S   fastest air allowed; 6\n",
     check_command},
    {"diesel", "work out the air a diesel fleet needs",
     "bratticeworks diesel [--per-kw M3/S] [--weighted] KW...",
     "Adds up the rated power of the engines working in a split and multiplies it by the air\n"
     "the regulations ask for each kW.\n\n"
     "  --per-kw M3/S   air for each kW of rated power; 0.06 by default\n"
     "  --weighted      count the largest engine in full, the next at 75% and the rest at 50%\n",
     diesel_command},
    {"duct", "work out the duty of an auxiliary fan and its duct",
     "bratticeworks duct --length M --diameter M (--face M3/S | --fan CURVE) [OPTIONS]",
     "Follows the air from the fan down a forcing duct to a blind heading, joint by joint,\n"
     "with what each joint leaks. Given the air the face needs it finds the fan's duty; given\n"
     "a fan curve it finds what reaches the face.\n\n"
     "  --length M        the duct's length from the fan to the outlet\n"
     "  --diameter M      its diameter\n"
     "  --face M3/S       the air the face needs\n"
     "  --fan CURVE       a fan curve file to drive the duct with instead\n"
     "  --k KG/M3         the duct's friction factor; 0.0037 by default\n"
     "  --joints M        the distance between joints; 10 by default\n"
     "  --leakage M3/S    what 100 m of duct leaks at 1000 Pa; none by default\n"
     "  --density KG/M3   the density of the air; 1.2 by default\n"
     "  --every M         the step of the table along the duct; 50 by default\n",
     duct_command},
    {"fan", "fit a fan curve and find its duty",
     "bratticeworks fan [--resistance R] [--speed RATIO] [--density KG/M3] CURVE",
     "Fits the manufacturer's points of a fan curve, one a line as quantity, pressure and\n"
     "optionally shaft power, and prints the fitted curve across them with the stall point\n"
     "at the peak of the pressure. Exits with 3 when the fan cannot meet the resistance.\n\n"
     "  --resistance R     find where the fan meets a system of R Ns2/m8\n"
     "  --speed RATIO      run the fan at this fraction of the speed of its curve\n"
     "  --density KG/M3    run the fan in air of this density\n",
     fan_command},
    {"fumes", "time how long blasting fumes take to clear",
     "bratticeworks fumes --volume M3 --quantity M3/S --start PPM --target PPM [--every MIN]",
     "Treats the heading as perfectly mixed, so the fumes fall away exponentially with the\n"
     "air that sweeps it, and prints the time to the re-entry concentration with the\n"
     "concentration along the way.\n\n"
     "  --volume M3      the volume of the heading the fumes fill\n"
     "  --quantity M3/S  the air reaching the face\n"
     "  --start PPM      the concentration just after the blast\n"
     "  --target PPM     the concentration at which people may go back in\n"
     "  --every MIN      the step of the table; 5 minutes by default\n",
     fumes_command},
    {"methane", "work out the air that dilutes a methane emission",
     "bratticeworks methane --emission M3/S [--limit PCT] [--intake PCT] [--width M --velocity "
     "M/S]",
     "Prints the air that holds an emission of methane to its limit given what the intake air\n"
     "already carries, and with a width and velocity the layering number of the roof. Exits\n"
     "with 3 when the gas would lie in a layer.\n\n"
     "  --emission M3/S  the methane given off\n"
     "  --limit PCT      the most the return may carry; 1% by default\n"
     "  --intake PCT     what the intake already carries; none by default\n"
     "  --width M        the width of the roof the gas feeds into\n"
     "  --velocity M/S   the air velocity along it\n",
     methane_command},
    {"solve", "work out how the air divides through a network",
     "bratticeworks solve [--junctions] [--json | --csv] NETWORK",
     "Distributes the air through every airway by the Hardy Cross method and prints each\n"
     "airway's quantity, velocity and pressure drop, the duty of every fan and the regulator\n"
     "each fixed quantity needs, with the opening to cut where the airway's section is known,\n"
     "or the booster it would need where the split is too stiff.\n"
     "Where the air in the shafts differs in density from the outside air, the natural\n"
     "ventilation pressure around each mesh is printed as well.\n\n"
     "  --junctions   also print the pressure at each junction against the outside air\n"
     "  --json        write the airways, fans, junctions and natural ventilation as JSON\n"
     "  --csv         write the airway table, or with --junctions the junction table, as\n"
     "                comma separated values\n",
     solve_command},
    {"survey", "reduce a pressure survey to resistances",
     "bratticeworks survey [--airways] [--tolerance PCT] SURVEY",
     "Reduces each leg of a gauge and tube or barometer survey to its resistance, at the\n"
     "density it was measured in and at standard density, and to the friction factor of the\n"
     "Atkinson equation where its length and section were measured. Then checks that the\n"
     "quantities balance at every station where legs meet, and exits with 3 when one is out\n"
     "by more than the tolerance.\n\n"
     "  --airways         print the legs as airway lines for a network file instead\n"
     "  --tolerance PCT   how far a station may be out of balance; 5 percent by default\n",
     survey_command},
}};

void print_usage(std::ostream& out) {
    out << "usage: bratticeworks COMMAND [OPTIONS] FILE\n\ncommands:\n";
    for (const auto& c : commands) {
        out << std::format("  {:<12}{}\n", c.name, c.summary);
    }
    out << "\nRun 'bratticeworks COMMAND --help' for the options of a command.\n";
}

}  // namespace

int run(const std::vector<std::string>& words, std::istream& in, std::ostream& out,
        std::ostream& err) {
    if (words.empty()) {
        print_usage(err);
        return 2;
    }
    const std::string& name = words[0];
    if (name == "help" || name == "--help" || name == "-h") {
        if (words.size() > 1) {
            for (const auto& c : commands) {
                if (c.name == words[1]) {
                    out << "usage: " << c.usage << "\n\n" << c.details;
                    return 0;
                }
            }
            err << "bratticeworks: no help for '" << words[1] << "', which is not a command\n";
            print_usage(err);
            return 2;
        }
        print_usage(out);
        return 0;
    }
    if (name == "--version") {
        out << "bratticeworks " << bw::version << '\n';
        return 0;
    }
    for (const auto& c : commands) {
        if (c.name != name) {
            continue;
        }
        Args args(std::vector<std::string>(words.begin() + 1, words.end()));
        Streams io{in, out};
        try {
            if (args.flag("help")) {
                out << "usage: " << c.usage << "\n\n" << c.details;
                return 0;
            }
            return c.run(args, io);
        } catch (const UsageError& e) {
            err << "bratticeworks " << c.name << ": " << e.what() << "\nusage: " << c.usage << '\n';
            return 2;
        } catch (const InputError& e) {
            err << "bratticeworks " << c.name << ": " << e.what() << '\n';
            return 1;
        }
    }
    err << "bratticeworks: unknown command '" << name << "'\n";
    print_usage(err);
    return 2;
}

}  // namespace bw::cli
