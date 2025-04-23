#include "bratticeworks/survey.hpp"

#include <cmath>
#include <format>

#include "bratticeworks/air.hpp"
#include "bratticeworks/error.hpp"
#include "bratticeworks/lines.hpp"
#include "bratticeworks/text.hpp"
#include "bratticeworks/units.hpp"

namespace bw {

namespace {

enum class Part { none, survey, stations, base, legs };

/// "09:42" as minutes after midnight.
double clock(std::string_view s) {
    auto colon = s.find(':');
    auto h = colon == std::string_view::npos ? std::nullopt : text::integer(s.substr(0, colon));
    auto m = colon == std::string_view::npos ? std::nullopt : text::integer(s.substr(colon + 1));
    if (!h || !m || *h < 0 || *h > 23 || *m < 0 || *m > 59 || s.size() - colon != 3) {
        throw InputError(std::format("a time is HH:MM, not '{}'", s));
    }
    return *h * 60.0 + *m;
}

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
    } else if (key == "anemometer") {
        auto f = text::fields(value);
        if (f.size() != 2) {
            throw InputError("an anemometer calibration is an offset and a slope");
        }
        survey.anemometer = {number(f[0], "offset"), positive(f[1], "slope")};
    } else if (key == "observer") {
        survey.observer = number(value, "observer area");
        if (survey.observer < 0) {
            throw InputError("an observer cannot take up negative space");
        }
    } else {
        throw InputError(std::format("unknown survey setting '{}'", key));
    }
}

Station station_line(std::string_view line) {
    auto f = text::fields(line);
    if (f.size() < 3 || f.size() > 6) {
        throw InputError(
            "a station is a name, an elevation, a pressure and optionally the dry "
            "bulb, wet bulb and time");
    }
    Station st;
    st.name = std::string(f[0]);
    st.elevation = number(f[1], "elevation");
    st.pressure = positive(f[2], "pressure");
    if (f.size() >= 4) {
        st.dry = number(f[3], "dry bulb");
    }
    if (f.size() >= 5) {
        st.wet = number(f[4], "wet bulb");
        if (*st.wet > *st.dry) {
            throw InputError(
                std::format("the wet bulb {} reads above the dry bulb {}", f[4], f[3]));
        }
    }
    if (f.size() == 6) {
        st.minutes = clock(f[5]);
    }
    return st;
}

BaseReading base_line(std::string_view line) {
    auto f = text::fields(line);
    if (f.size() != 2) {
        throw InputError("a base reading is a time and a pressure");
    }
    return {clock(f[0]), positive(f[1], "pressure")};
}

SurveyLeg leg(const Survey& survey, const std::vector<std::string>& t, int line) {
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
    std::optional<double> velocity;
    std::string measured;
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
        } else if (key == "velocity") {
            velocity = number(value, "velocity");
            measured = key;
        } else if (key == "smoke") {
            auto slash = value.find('/');
            if (slash == std::string_view::npos) {
                throw InputError(std::format("a smoke timing is metres/seconds, not '{}'", value));
            }
            velocity = traverse::smoke(number(value.substr(0, slash), "distance"),
                                       number(value.substr(slash + 1), "time"));
            measured = key;
        } else if (key == "pitot") {
            velocity = number(value, "velocity pressure");
            measured = key;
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
    if (velocity) {
        if (quantity) {
            throw InputError(
                std::format("leg {} gives both quantity= and {}=", l.airway, measured));
        }
        if (!l.section) {
            throw InputError(
                std::format("leg {} needs a section to turn its {} reading into a "
                            "quantity",
                            l.airway, measured));
        }
        double v = *velocity;
        if (measured == "velocity") {
            v = traverse::observer_corrected(traverse::calibrated(v, survey.anemometer),
                                             l.section->area, survey.observer);
        } else if (measured == "pitot") {
            v = traverse::pitot(v, l.density.value_or(survey.density));
        }
        l.quantity = v * l.section->area;
        quantity = true;
    }
    if (!quantity) {
        throw InputError(
            std::format("leg {} needs quantity=, velocity=, smoke= or pitot=", l.airway));
    }
    if (!drop) {
        const Station* a = survey.station(l.from);
        const Station* b = survey.station(l.to);
        if (!a || !b) {
            throw InputError(std::format("leg {} has no drop= and no barometer reading at {}",
                                         l.airway, a ? l.to : l.from));
        }
        l.frictional_drop = survey.barometer_drop(*a, *b);
        if (!l.density) {
            l.density = 0.5 * (survey.density_at(*a) + survey.density_at(*b));
        }
    }
    return l;
}

}  // namespace

const Station* Survey::station(std::string_view wanted) const {
    for (const auto& s : stations) {
        if (s.name == wanted) {
            return &s;
        }
    }
    return nullptr;
}

double Survey::corrected_pressure(const Station& st) const {
    if (base.empty() || !st.minutes) {
        return st.pressure;
    }
    // The base barometer at the time of the reading, between the readings either side of it.
    double t = *st.minutes;
    double at = base.front().pressure;
    if (t >= base.back().minutes) {
        at = base.back().pressure;
    } else {
        for (std::size_t i = 1; i < base.size(); ++i) {
            if (t <= base[i].minutes) {
                const auto& a = base[i - 1];
                const auto& b = base[i];
                double f = b.minutes > a.minutes ? (t - a.minutes) / (b.minutes - a.minutes) : 0;
                at = t <= a.minutes ? a.pressure : a.pressure + f * (b.pressure - a.pressure);
                break;
            }
        }
    }
    return st.pressure - (at - base.front().pressure);
}

double Survey::density_at(const Station& st) const {
    if (!st.dry) {
        return density;
    }
    if (st.wet) {
        return air::from_psychrometer(st.pressure, *st.dry, *st.wet).density;
    }
    return air::dry_density(st.pressure, *st.dry);
}

double Survey::barometer_drop(const Station& from, const Station& to) const {
    double mean = 0.5 * (density_at(from) + density_at(to));
    return corrected_pressure(from) - corrected_pressure(to) +
           mean * units::gravity * (from.elevation - to.elevation);
}

std::vector<StationBalance> balance(const Survey& survey) {
    std::vector<StationBalance> all;
    auto slot = [&](const std::string& name) -> std::size_t {
        for (std::size_t i = 0; i < all.size(); ++i) {
            if (all[i].station == name) {
                return i;
            }
        }
        all.push_back({name, 0, 0});
        return all.size() - 1;
    };
    for (const auto& l : survey.legs) {
        auto from = slot(l.from);
        auto to = slot(l.to);
        double q = std::abs(l.quantity);
        if (l.quantity >= 0) {
            all[from].out += q;
            all[to].in += q;
        } else {
            all[from].in += q;
            all[to].out += q;
        }
    }
    // Where the survey begins or ends, or a leg was not measured, air is seen going only one way
    // and the station says nothing about the survey's quality.
    std::vector<StationBalance> out;
    for (const auto& s : all) {
        if (s.in > 0 && s.out > 0) {
            out.push_back(s);
        }
    }
    return out;
}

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
    std::vector<std::pair<int, std::vector<std::string>>> legs;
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
                } else if (text::trim(name) == "stations") {
                    part = Part::stations;
                } else if (text::trim(name) == "base") {
                    part = Part::base;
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
                case Part::stations: {
                    auto st = station_line(line);
                    if (survey.station(st.name)) {
                        throw InputError(std::format("station {} is read twice", st.name));
                    }
                    survey.stations.push_back(std::move(st));
                    break;
                }
                case Part::base:
                    survey.base.push_back(base_line(line));
                    if (survey.base.size() > 1 &&
                        survey.base.back().minutes <= survey.base[survey.base.size() - 2].minutes) {
                        throw InputError("base readings must run forward in time");
                    }
                    break;
                case Part::legs:
                    legs.emplace_back(number, text::tokens(line));
                    break;
            }
        } catch (const InputError& e) {
            if (e.line() > 0) {
                throw;
            }
            throw InputError(e.what(), number);
        }
    }
    // Legs come last so that the stations and settings they lean on are all known.
    for (const auto& [number, tokens] : legs) {
        try {
            survey.legs.push_back(leg(survey, tokens, number));
        } catch (const InputError& e) {
            throw InputError(e.what(), number);
        }
    }
    if (survey.legs.empty()) {
        throw InputError("the survey has no legs");
    }
    return survey;
}

}  // namespace bw
