#include "bratticeworks/table.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace bw {

Table& Table::column(std::string header, Align align) {
    headers_.push_back(std::move(header));
    aligns_.push_back(align);
    return *this;
}

Table& Table::row(std::vector<std::string> cells) {
    if (cells.size() > headers_.size()) {
        throw std::logic_error("table row has more cells than the table has columns");
    }
    cells.resize(headers_.size());
    rows_.push_back(std::move(cells));
    return *this;
}

void Table::print(std::ostream& out, int indent) const {
    std::vector<std::size_t> width(headers_.size());
    for (std::size_t c = 0; c < headers_.size(); ++c) {
        width[c] = headers_[c].size();
        for (const auto& r : rows_) {
            width[c] = std::max(width[c], r[c].size());
        }
    }
    std::string margin(static_cast<std::size_t>(std::max(indent, 0)), ' ');
    auto line = [&](const std::vector<std::string>& cells) {
        std::string s = margin;
        for (std::size_t c = 0; c < cells.size(); ++c) {
            if (c > 0) {
                s += "  ";
            }
            std::string pad(width[c] - cells[c].size(), ' ');
            s += aligns_[c] == Align::right ? pad + cells[c] : cells[c] + pad;
        }
        while (!s.empty() && s.back() == ' ') {
            s.pop_back();
        }
        out << s << '\n';
    };
    line(headers_);
    std::size_t total = 0;
    for (std::size_t c = 0; c < width.size(); ++c) {
        total += width[c] + (c > 0 ? 2 : 0);
    }
    out << margin << std::string(total, '-') << '\n';
    for (const auto& r : rows_) {
        line(r);
    }
}

namespace {

std::string csv_cell(const std::string& cell) {
    bool quote = cell.find_first_of(",\"\r\n") != std::string::npos ||
                 (!cell.empty() && (cell.front() == ' ' || cell.back() == ' '));
    if (!quote) {
        return cell;
    }
    std::string out = "\"";
    for (char c : cell) {
        out += c;
        if (c == '"') {
            out += '"';
        }
    }
    return out + "\"";
}

}  // namespace

void Table::print_csv(std::ostream& out) const {
    auto line = [&](const std::vector<std::string>& cells, bool header) {
        for (std::size_t c = 0; c < cells.size(); ++c) {
            out << (c > 0 ? "," : "") << csv_cell(header && cells[c].empty() ? "note" : cells[c]);
        }
        out << '\n';
    };
    line(headers_, true);
    for (const auto& r : rows_) {
        line(r, false);
    }
}

std::string fixed(double value, int decimals) {
    std::string s = std::format("{:.{}f}", value, std::max(decimals, 0));
    if (s.front() == '-' && s.find_first_not_of("-0.") == std::string::npos) {
        s.erase(0, 1);
    }
    return s;
}

std::string fixed_or_dash(const std::optional<double>& value, int decimals) {
    return value ? fixed(*value, decimals) : "-";
}

}  // namespace bw
