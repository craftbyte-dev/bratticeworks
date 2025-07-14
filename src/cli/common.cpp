#include "common.hpp"

#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/network_reader.hpp"
#include "bratticeworks/table.hpp"
#include "bratticeworks/version.hpp"

namespace bw::cli {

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

FanCurve load_fan(const std::string& path, Streams& io) {
    return read_fan_curve(path == "-" ? text::read_all(io.in) : text::read_file(path));
}

Solution solved(const Network& n) {
    try {
        return solve(n);
    } catch (const NetworkError& e) {
        throw InputError(e.what());
    }
}

double required(Args& args, std::string_view name) {
    auto v = args.number(name);
    if (!v) {
        throw UsageError(std::format("--{} is needed", name));
    }
    return *v;
}

std::string count(std::size_t n, std::string_view noun) {
    return std::format("{} {}{}", n, noun, n == 1 ? "" : "s");
}

std::string id_of(const Network& n, std::size_t branch) {
    return n.branch(branch).id;
}

std::string percent(const std::optional<double>& e) {
    return e ? fixed(*e * 100.0, 1) : "-";
}

std::string section_text(const airway::Section& s) {
    return std::format("area {} per {}", fixed(s.area, 3), fixed(s.perimeter, 3));
}

std::string generator() {
    return std::string("bratticeworks ") + bw::version;
}

}  // namespace bw::cli
