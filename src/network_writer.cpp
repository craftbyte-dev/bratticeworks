#include "bratticeworks/network_writer.hpp"

#include <format>
#include <string>

namespace bw {

namespace {

/// A number in the shortest form that reads back the same.
std::string exact(double v) {
    return std::format("{}", v);
}

/// A value in quotes, which the reader takes whole. A quote inside it would end it early, so it
/// becomes an apostrophe.
std::string quoted(std::string s) {
    for (char& c : s) {
        if (c == '"') {
            c = '\'';
        }
    }
    return "\"" + s + "\"";
}

}  // namespace

void write_network(const Network& n, std::ostream& out) {
    out << "# Written by bratticeworks.\n\n[network]\n";
    if (!n.name.empty()) {
        out << "name = " << n.name << '\n';
    }
    out << "density = " << exact(n.density) << '\n';
    if (n.outside_density) {
        out << "outside = " << exact(*n.outside_density) << '\n';
    }
    out << "\n[junctions]\n";
    for (const auto& j : n.junctions()) {
        out << j.name << ' ' << exact(j.elevation) << (j.surface ? " surface" : "") << '\n';
    }
    for (const auto& f : n.fans()) {
        const auto& c = f.curve;
        out << "\n[fan " << f.name << "]\n";
        out << "degree = " << c.degree() << '\n';
        out << "density = " << exact(c.rated_density()) << '\n';
        if (c.speed_ratio() != 1.0) {
            out << "speed = " << exact(c.speed_ratio()) << '\n';
        }
        for (const auto& p : c.points()) {
            out << exact(p.quantity) << ' ' << exact(p.pressure);
            if (p.power) {
                out << ' ' << exact(*p.power);
            }
            out << '\n';
        }
    }
    out << "\n[airways]\n";
    for (const auto& b : n.branches()) {
        out << b.id << ' ' << n.junction(b.from).name << ' ' << n.junction(b.to).name
            << " r=" << exact(b.resistance);
        if (b.area) {
            out << " area=" << exact(*b.area);
        }
        if (b.length > 0) {
            out << " l=" << exact(b.length);
        }
        if (b.fan) {
            out << " fan=" << n.fan(*b.fan).name;
        }
        if (b.fixed_quantity) {
            out << " fixed=" << exact(*b.fixed_quantity);
        }
        if (b.density) {
            out << " density=" << exact(*b.density);
        }
        if (b.min_velocity) {
            out << " vmin=" << exact(*b.min_velocity);
        }
        if (b.max_velocity) {
            out << " vmax=" << exact(*b.max_velocity);
        }
        if (!b.note.empty()) {
            out << " note=" << quoted(b.note);
        }
        out << '\n';
    }
}

}  // namespace bw
