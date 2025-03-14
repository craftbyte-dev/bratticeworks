#include "bratticeworks/numeric.hpp"

#include <algorithm>
#include <cmath>
#include <format>
#include <set>

#include "bratticeworks/error.hpp"

namespace bw::numeric {

std::optional<std::vector<double>> solve(std::vector<std::vector<double>> a,
                                         std::vector<double> b) {
    std::size_t n = b.size();
    double scale = 0;
    for (const auto& row : a) {
        for (double v : row) {
            scale = std::max(scale, std::abs(v));
        }
    }
    if (scale == 0) {
        return std::nullopt;
    }
    for (std::size_t col = 0; col < n; ++col) {
        std::size_t pivot = col;
        for (std::size_t r = col + 1; r < n; ++r) {
            if (std::abs(a[r][col]) > std::abs(a[pivot][col])) {
                pivot = r;
            }
        }
        if (std::abs(a[pivot][col]) <= 1e-13 * scale) {
            return std::nullopt;
        }
        std::swap(a[col], a[pivot]);
        std::swap(b[col], b[pivot]);
        for (std::size_t r = col + 1; r < n; ++r) {
            double f = a[r][col] / a[col][col];
            for (std::size_t c = col; c < n; ++c) {
                a[r][c] -= f * a[col][c];
            }
            b[r] -= f * b[col];
        }
    }
    std::vector<double> x(n);
    for (std::size_t i = n; i-- > 0;) {
        double sum = b[i];
        for (std::size_t c = i + 1; c < n; ++c) {
            sum -= a[i][c] * x[c];
        }
        x[i] = sum / a[i][i];
    }
    return x;
}

std::vector<double> polyfit(std::span<const double> x, std::span<const double> y, int degree) {
    if (x.size() != y.size()) {
        throw InputError("a curve needs as many y values as x values");
    }
    if (degree < 0) {
        throw InputError("a polynomial cannot have a negative degree");
    }
    auto terms = static_cast<std::size_t>(degree) + 1;
    std::set<double> distinct(x.begin(), x.end());
    if (distinct.size() < terms) {
        throw InputError(
            std::format("a curve of degree {} needs at least {} distinct points, not {}", degree,
                        terms, distinct.size()));
    }
    double s = 0;
    for (double v : x) {
        s = std::max(s, std::abs(v));
    }
    if (s == 0) {
        s = 1;
    }
    // Normal equations in the scaled variable u = x / s.
    std::vector<std::vector<double>> a(terms, std::vector<double>(terms, 0.0));
    std::vector<double> b(terms, 0.0);
    for (std::size_t i = 0; i < x.size(); ++i) {
        double u = x[i] / s;
        std::vector<double> pow(2 * terms - 1, 1.0);
        for (std::size_t k = 1; k < pow.size(); ++k) {
            pow[k] = pow[k - 1] * u;
        }
        for (std::size_t r = 0; r < terms; ++r) {
            for (std::size_t c = 0; c < terms; ++c) {
                a[r][c] += pow[r + c];
            }
            b[r] += pow[r] * y[i];
        }
    }
    auto coef = solve(std::move(a), std::move(b));
    if (!coef) {
        throw InputError("the points do not determine a curve");
    }
    // Back to powers of x.
    double f = 1;
    for (double& c : *coef) {
        c /= f;
        f *= s;
    }
    return *coef;
}

double polyval(std::span<const double> coefficients, double x) {
    double v = 0;
    for (std::size_t i = coefficients.size(); i-- > 0;) {
        v = v * x + coefficients[i];
    }
    return v;
}

double polyslope(std::span<const double> coefficients, double x) {
    double v = 0;
    for (std::size_t i = coefficients.size(); i-- > 1;) {
        v = v * x + static_cast<double>(i) * coefficients[i];
    }
    return v;
}

std::optional<double> bisect(const std::function<double(double)>& f, double lo, double hi,
                             double tolerance) {
    double flo = f(lo);
    double fhi = f(hi);
    if (flo == 0) {
        return lo;
    }
    if (fhi == 0) {
        return hi;
    }
    if ((flo < 0) == (fhi < 0)) {
        return std::nullopt;
    }
    for (int i = 0; i < 200 && std::abs(hi - lo) > tolerance; ++i) {
        double mid = 0.5 * (lo + hi);
        double fm = f(mid);
        if (fm == 0) {
            return mid;
        }
        if ((fm < 0) == (flo < 0)) {
            lo = mid;
            flo = fm;
        } else {
            hi = mid;
        }
    }
    return 0.5 * (lo + hi);
}

double golden_minimum(const std::function<double(double)>& f, double lo, double hi,
                      double tolerance) {
    const double r = (std::sqrt(5.0) - 1.0) / 2.0;
    double a = lo;
    double b = hi;
    double c = b - r * (b - a);
    double d = a + r * (b - a);
    double fc = f(c);
    double fd = f(d);
    while (std::abs(b - a) > tolerance * std::max(1.0, std::abs(a) + std::abs(b))) {
        if (fc < fd) {
            b = d;
            d = c;
            fd = fc;
            c = b - r * (b - a);
            fc = f(c);
        } else {
            a = c;
            c = d;
            fc = fd;
            d = a + r * (b - a);
            fd = f(d);
        }
    }
    return 0.5 * (a + b);
}

}  // namespace bw::numeric
