#include "bratticeworks/gas.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <functional>
#include <vector>

#include "bratticeworks/error.hpp"
#include "bratticeworks/units.hpp"

namespace bw::gas {

namespace {

void check_fraction(double c, const char* what) {
    if (!(c >= 0 && c < 1)) {
        throw InputError(std::format("{} must be a fraction from 0 up to 1, not {}", what, c));
    }
}

void check_positive(double v, const char* what) {
    if (!(v > 0) || !std::isfinite(v)) {
        throw InputError(std::format("{} must be positive, not {}", what, v));
    }
}

double flux(double emission, double width) {
    check_positive(emission, "the emission");
    check_positive(width, "the width");
    return units::gravity * methane_buoyancy * emission / width;
}

}  // namespace

double concentration(double emission, double air, double intake) {
    check_fraction(intake, "the intake concentration");
    if (!(emission >= 0) || !(air >= 0) || emission + air == 0) {
        throw InputError("an emission and the air it mixes with cannot both be nothing");
    }
    return (emission + air * intake) / (emission + air);
}

double dilution_quantity(double emission, double limit, double intake) {
    check_fraction(limit, "the limit");
    check_fraction(intake, "the intake concentration");
    if (!(emission >= 0)) {
        throw InputError(std::format("an emission cannot be {}", emission));
    }
    if (intake >= limit) {
        throw InputError(
            std::format("the intake already holds {:.3g}%, at or over the {:.3g}% "
                        "limit, so no quantity of it can dilute the gas",
                        intake * 100, limit * 100));
    }
    // (q + Q ci) / (q + Q) = c
    return emission * (1.0 - limit) / (limit - intake);
}

double layering_number(double velocity, double emission, double width) {
    return velocity / std::cbrt(flux(emission, width));
}

double layering_velocity(double layering, double emission, double width) {
    check_positive(layering, "the layering number");
    return layering * std::cbrt(flux(emission, width));
}

double diesel_quantity(std::span<const double> ratings, double per_kw, Fleet rule) {
    check_positive(per_kw, "the air per kW");
    std::vector<double> sorted(ratings.begin(), ratings.end());
    for (double r : sorted) {
        check_positive(r, "an engine rating");
    }
    std::sort(sorted.begin(), sorted.end(), std::greater<>());
    double kw = 0;
    for (std::size_t i = 0; i < sorted.size(); ++i) {
        double share = 1.0;
        if (rule == Fleet::weighted) {
            share = i == 0 ? 1.0 : i == 1 ? 0.75 : 0.5;
        }
        kw += share * sorted[i];
    }
    return kw * per_kw;
}

double fumes_after(double start, double volume, double quantity, double seconds) {
    check_positive(volume, "the heading volume");
    check_positive(quantity, "the quantity");
    return start * std::exp(-quantity * seconds / volume);
}

double clearance_time(double start, double target, double volume, double quantity) {
    check_positive(volume, "the heading volume");
    check_positive(quantity, "the quantity");
    check_positive(target, "the target concentration");
    if (target > start) {
        throw InputError(std::format("the fumes start at {} and are already below the target {}",
                                     start, target));
    }
    return volume / quantity * std::log(start / target);
}

}  // namespace bw::gas
