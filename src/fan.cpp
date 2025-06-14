#include "bratticeworks/fan.hpp"

#include <algorithm>
#include <cmath>
#include <format>

#include "bratticeworks/error.hpp"
#include "bratticeworks/numeric.hpp"

namespace bw {

FanCurve FanCurve::fit(std::vector<FanPoint> points, int degree, double density) {
    if (!(density > 0)) {
        throw InputError(std::format("a fan curve's density must be positive, not {}", density));
    }
    std::sort(points.begin(), points.end(),
              [](const FanPoint& a, const FanPoint& b) { return a.quantity < b.quantity; });
    std::vector<double> q;
    std::vector<double> p;
    std::vector<double> pq;
    std::vector<double> pw;
    bool any_power = false;
    bool all_power = true;
    double highest = 0;
    for (const auto& pt : points) {
        if (!(pt.quantity >= 0) || !std::isfinite(pt.pressure)) {
            throw InputError(
                std::format("a fan curve point at {} m3/s cannot be used", pt.quantity));
        }
        q.push_back(pt.quantity);
        p.push_back(pt.pressure);
        highest = std::max(highest, pt.pressure);
        if (pt.power) {
            any_power = true;
            pq.push_back(pt.quantity);
            pw.push_back(*pt.power);
        } else {
            all_power = false;
        }
    }
    if (!(highest > 0)) {
        throw InputError("a fan curve needs at least one point with a positive pressure");
    }
    if (any_power && !all_power) {
        throw InputError("give a power at every point of a fan curve or at none");
    }
    FanCurve c;
    c.points_ = std::move(points);
    c.pressure_coef_ = numeric::polyfit(q, p, degree);
    if (any_power) {
        c.power_coef_ = numeric::polyfit(pq, pw, std::min(degree, 3));
    }
    c.base_density_ = density;
    c.density_ = density;
    double sum = 0;
    for (std::size_t i = 0; i < q.size(); ++i) {
        double r = numeric::polyval(c.pressure_coef_, q[i]) - p[i];
        sum += r * r;
    }
    c.rms_ = std::sqrt(sum / static_cast<double>(q.size()));
    return c;
}

double FanCurve::pressure(double quantity) const {
    // p'(Q) = rho'/rho n^2 p(Q / n)
    return density_ / base_density_ * speed_ * speed_ *
           numeric::polyval(pressure_coef_, quantity / speed_);
}

double FanCurve::slope(double quantity) const {
    return density_ / base_density_ * speed_ *
           numeric::polyslope(pressure_coef_, quantity / speed_);
}

std::optional<double> FanCurve::power(double quantity) const {
    if (power_coef_.empty()) {
        return std::nullopt;
    }
    return density_ / base_density_ * speed_ * speed_ * speed_ *
           numeric::polyval(power_coef_, quantity / speed_);
}

std::optional<double> FanCurve::efficiency(double quantity) const {
    auto shaft = power(quantity);
    if (!shaft || *shaft <= 0) {
        return std::nullopt;
    }
    return pressure(quantity) * quantity / (*shaft * 1000.0);
}

double FanCurve::min_quantity() const {
    return points_.front().quantity * speed_;
}

double FanCurve::max_quantity() const {
    return points_.back().quantity * speed_;
}

double FanCurve::stall_quantity() const {
    // Scan the span of the points for the highest pressure; a fine grid is plenty for a cubic.
    double lo = min_quantity();
    double hi = max_quantity();
    double best = lo;
    double best_p = pressure(lo);
    constexpr int steps = 400;
    for (int i = 1; i <= steps; ++i) {
        double qv = lo + (hi - lo) * i / steps;
        double pv = pressure(qv);
        if (pv > best_p) {
            best = qv;
            best_p = pv;
        }
    }
    return best;
}

std::optional<double> FanCurve::operating_point(double resistance) const {
    if (!(resistance >= 0)) {
        throw InputError(std::format("a system resistance cannot be {}", resistance));
    }
    auto excess = [&](double qv) { return pressure(qv) - resistance * qv * qv; };
    double lo = stall_quantity();
    double hi = 2.0 * max_quantity();
    if (excess(lo) < 0) {
        return std::nullopt;
    }
    return numeric::bisect(excess, lo, hi);
}

std::optional<double> FanCurve::speed_for(double quantity, double pressure) const {
    if (!(quantity > 0) || !(pressure > 0)) {
        throw InputError(
            std::format("a duty needs a positive quantity and pressure, not {} m3/s at {} Pa",
                        quantity, pressure));
    }
    auto meets = operating_point(pressure / (quantity * quantity));
    if (!meets) {
        return std::nullopt;
    }
    return quantity / *meets;
}

FanCurve FanCurve::scaled(double speed_ratio, double density) const {
    if (!(speed_ratio > 0) || !(density > 0)) {
        throw InputError(std::format("cannot scale a fan to speed ratio {} and density {}",
                                     speed_ratio, density));
    }
    FanCurve out = *this;
    out.speed_ = speed_ * speed_ratio;
    out.density_ = density;
    return out;
}

namespace {

constexpr int combined_points = 12;

/// The quantity at which a curve gives a pressure on the stable side of its peak.
std::optional<double> quantity_at(const FanCurve& c, double p) {
    return numeric::bisect([&](double q) { return c.pressure(q) - p; }, c.stall_quantity(),
                           c.max_quantity());
}

}  // namespace

FanCurve series(const FanCurve& a, const FanCurve& b) {
    double lo = std::max(a.min_quantity(), b.min_quantity());
    double hi = std::min(a.max_quantity(), b.max_quantity());
    if (!(hi > lo)) {
        throw InputError("fans in series must share some range of quantity");
    }
    std::vector<FanPoint> pts;
    bool power = a.power(lo) && b.power(lo);
    for (int i = 0; i < combined_points; ++i) {
        double q = lo + (hi - lo) * i / (combined_points - 1);
        FanPoint p{q, a.pressure(q) + b.pressure(q), std::nullopt};
        if (power) {
            p.power = *a.power(q) + *b.power(q);
        }
        pts.push_back(p);
    }
    return FanCurve::fit(std::move(pts), 3, a.density());
}

FanCurve parallel(const FanCurve& a, const FanCurve& b) {
    // Between the higher of the two curves' lowest pressures and the lower of their peaks.
    double lo = std::max(a.pressure(a.max_quantity()), b.pressure(b.max_quantity()));
    double hi = std::min(a.pressure(a.stall_quantity()), b.pressure(b.stall_quantity()));
    if (!(hi > lo)) {
        throw InputError("fans in parallel must share some range of pressure");
    }
    std::vector<FanPoint> pts;
    for (int i = 0; i < combined_points; ++i) {
        // Stop just short of the peak, where the stable side begins.
        double p = lo + (hi - lo) * 0.98 * i / (combined_points - 1);
        auto qa = quantity_at(a, p);
        auto qb = quantity_at(b, p);
        if (qa && qb) {
            pts.push_back({*qa + *qb, p, std::nullopt});
        }
    }
    return FanCurve::fit(std::move(pts), 3, a.density());
}

}  // namespace bw
