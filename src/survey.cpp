#include "bratticeworks/survey.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/text.hpp"
#include "bratticeworks/units.hpp"

namespace bw {

namespace {

enum class Part { none, survey, legs };

double number(std::string_view s, std::string_view what) {
    auto v = text::number(s);
    if (!v) {
        throw InputError(std::format("{} '{}' is not a number", what, s));
    }
    return *v;
}

double positive(std::string_view s, std::string_view what) {
    double v = number(s, what);
    if (!(v > 0)) {
        throw InputError(std::format("{} must be positive, not {}", what, s));
    }
    return v;
}

void setting(Survey& survey, std::string_view line) {
    auto eq = line.find('=');
    if (eq == std::string_view::npos) {
        throw InputError(std::format("expected key = value, not '{}'", line));
    }
    auto key = text::lower(text::trim(line.substr(0, eq)));
    auto value = text::trim(line.substr(eq + 1));
    if (key == "name") {
        survey.name = std::string(value);
    } else if (key == "date") {
        survey.date = std::string(value);
    } else if (key == "density") {
        survey.density = positive(value, "density");
    } else {
        throw InputError(std::format("unknown survey setting '{}'", key));
    }
}

SurveyLeg leg(const std::vector<std::string>& t, int line) {
    if (t.size() < 3) {
        throw InputError("a leg needs an airway, a from station and a to station");
    }
    SurveyLeg l;
    l.airway = t[0];
    l.from = t[1];
    l.to = t[2];
    l.line = line;
    bool drop = false;
    bool quantity = false;
    for (std::size_t i = 3; i < t.size(); ++i) {
        auto eq = t[i].find('=');
        if (eq == std::string::npos) {
            throw InputError(std::format("expected key=value, not '{}'", t[i]));
        }
        auto key = text::lower(t[i].substr(0, eq));
        std::string_view value = std::string_view(t[i]).substr(eq + 1);
        if (key == "drop") {
            l.frictional_drop = number(value, "pressure drop");
            drop = true;
        } else if (key == "quantity") {
            l.quantity = number(value, "quantity");
            quantity = true;
        } else if (key == "l") {
            l.length = positive(value, "length");
        } else if (key == "section") {
            l.section = airway::parse_section(value);
        } else if (key == "density") {
            l.density = positive(value, "density");
        } else {
            throw InputError(std::format("unknown leg field '{}'", key));
        }
    }
    if (!drop || !quantity) {
        throw InputError(std::format("leg {} needs both drop= and quantity=", l.airway));
    }
    return l;
}

}  // namespace

std::vector<LegReduction> reduce(const Survey& survey) {
    std::vector<LegReduction> out;
    for (std::size_t i = 0; i < survey.legs.size(); ++i) {
        const auto& l = survey.legs[i];
        if (std::abs(l.quantity) < 1e-9) {
            throw InputError(
                std::format("leg {} carried no air, so it gives no resistance", l.airway), l.line);
        }
        LegReduction r;
        r.leg = i;
        // A drop measured against the air gives the same resistance as one measured with it.
        r.resistance = std::abs(l.frictional_drop) / (l.quantity * l.quantity);
        double density = survey.density_of(l);
        r.standard_resistance = r.resistance * units::standard_density / density;
        if (l.section) {
            r.velocity = std::abs(l.quantity) / l.section->area;
            if (l.length) {
                r.friction_factor =
                    airway::friction_factor(r.resistance, *l.length, *l.section, density);
            }
        }
        out.push_back(r);
    }
    return out;
}

Survey read_survey(std::string_view all) {
    Survey survey;
    Part part = Part::none;
    for (const auto& [number, raw] : text::lines(all)) {
        auto line = text::strip_comment(raw);
        if (line.empty()) {
            continue;
        }
        try {
            if (line.front() == '[') {
                auto name = text::lower(text::trim(line.substr(1, line.size() - 1)));
                if (line.back() != ']') {
                    throw InputError(std::format("a section header ends with ']': {}", line));
                }
                name.pop_back();
                if (text::trim(name) == "survey") {
                    part = Part::survey;
                } else if (text::trim(name) == "legs") {
                    part = Part::legs;
                } else {
                    throw InputError(std::format("unknown section {}", line));
                }
                continue;
            }
            switch (part) {
                case Part::none:
                    throw InputError("everything in a survey belongs to a section");
                case Part::survey:
                    setting(survey, line);
                    break;
                case Part::legs:
                    survey.legs.push_back(leg(text::tokens(line), number));
                    break;
            }
        } catch (const InputError& e) {
            if (e.line() > 0) {
                throw;
            }
            throw InputError(e.what(), number);
        }
    }
    if (survey.legs.empty()) {
        throw InputError("the survey has no legs");
    }
    return survey;
}

}  // namespace bw
