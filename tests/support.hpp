#pragma once

// Builders the tests share: airways from a few numbers and a fan with a known exact curve.

#include <cstddef>
#include <string>
#include <vector>

#include "bratticeworks/fan.hpp"
#include "bratticeworks/network.hpp"

namespace support {

/// An airway with only the fields most tests care about.
inline bw::Branch edge(std::string id, std::size_t from, std::size_t to, double resistance) {
    bw::Branch b;
    b.id = std::move(id);
    b.from = from;
    b.to = to;
    b.resistance = resistance;
    return b;
}

/// The points of a main fan whose curve is exactly p = 2000 + 20 Q - 0.1 Q^2 Pa with a shaft
/// power of 200 + 2 Q kW. It peaks at 3000 Pa at 100 m^3/s and meets 0.05 N s^2/m^8 at 200.
inline std::vector<bw::FanPoint> main_fan_points() {
    std::vector<bw::FanPoint> pts;
    for (double q : {240.0, 40.0, 80.0, 120.0, 160.0, 200.0}) {
        pts.push_back({q, 2000 + 20 * q - 0.1 * q * q, 200 + 2 * q});
    }
    return pts;
}

inline bw::Fan main_fan(std::string name = "main") {
    return {std::move(name), bw::FanCurve::fit(main_fan_points())};
}

/// Air down one shaft, through the workings and up the other to an exhausting main fan: junctions
/// DC and UC at the surface, PIT-BOTTOM and RETURN below; airways downcast, workings and upcast.
inline bw::Network single_loop(double r_down, double r_work, double r_up) {
    bw::Network n;
    auto fan = n.add_fan(main_fan());
    auto dc = n.add_junction({"DC", 0, true});
    auto uc = n.add_junction({"UC", 0, true});
    auto a = n.add_junction({"PIT-BOTTOM", -400, false});
    auto b = n.add_junction({"RETURN", -400, false});
    n.add_branch(edge("downcast", dc, a, r_down));
    n.add_branch(edge("workings", a, b, r_work));
    auto up = edge("upcast", b, uc, r_up);
    up.fan = fan;
    n.add_branch(up);
    return n;
}

/// The square law, for checking results by hand.
inline double drop(double r, double q) {
    return r * q * (q < 0 ? -q : q);
}

}  // namespace support
