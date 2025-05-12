#include "bratticeworks/schematic.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <string>

#include "bratticeworks/table.hpp"

namespace bw {

namespace {

std::string escaped(std::string_view text) {
    std::string out;
    for (char c : text) {
        if (c == '"' || c == '\\') {
            out += '\\';
        }
        out += c;
    }
    return out;
}

}  // namespace

std::string dot_quote(std::string_view name) {
    return "\"" + escaped(name) + "\"";
}

std::string dot_label(const std::vector<std::string>& lines) {
    std::string out = "\"";
    for (std::size_t i = 0; i < lines.size(); ++i) {
        out += (i ? "\\n" : "") + escaped(lines[i]);
    }
    return out + "\"";
}

void write_schematic(const Network& n, const Solution* s, std::ostream& out,
                     const SchematicStyle& style) {
    out << "digraph " << dot_quote(n.name.empty() ? "network" : n.name) << " {\n";
    if (style.left_to_right) {
        out << "  rankdir=LR;\n";
    }
    out << "  node [shape=ellipse, fontname=\"Helvetica\", fontsize=10];\n";
    out << "  edge [fontname=\"Helvetica\", fontsize=9];\n";
    for (const auto& j : n.junctions()) {
        out << "  " << dot_quote(j.name);
        if (j.surface) {
            out << " [shape=box, style=filled, fillcolor=\"#e8f0e0\"]";
        }
        out << ";\n";
    }
    double most = 0;
    if (s) {
        for (double q : s->quantity) {
            most = std::max(most, std::abs(q));
        }
    }
    for (std::size_t i = 0; i < n.branches().size(); ++i) {
        const auto& b = n.branch(i);
        std::string from = n.junction(b.from).name;
        std::string to = n.junction(b.to).name;
        double q = s ? s->quantity[i] : 0.0;
        if (q < 0) {
            std::swap(from, to);
        }
        std::vector<std::string> label{b.id};
        if (s && style.quantities) {
            label.push_back(fixed(std::abs(q), 1) + " m3/s");
        }
        std::vector<std::string> attrs{"label=" + dot_label(label)};
        if (s && most > 0) {
            double width = 0.5 + (style.widest - 0.5) * std::abs(q) / most;
            attrs.push_back(std::format("penwidth={:.2f}", width));
        }
        if (b.fan) {
            attrs.push_back("color=\"#c0392b\"");
            attrs.push_back("fontcolor=\"#c0392b\"");
        } else if (b.fixed_quantity) {
            attrs.push_back("color=\"#2e6da4\"");
        }
        if (s && std::abs(q) < 0.05) {
            attrs.push_back("style=dashed");
        }
        out << "  " << dot_quote(from) << " -> " << dot_quote(to) << " [";
        for (std::size_t a = 0; a < attrs.size(); ++a) {
            out << (a ? ", " : "") << attrs[a];
        }
        out << "];\n";
    }
    out << "}\n";
}

}  // namespace bw
