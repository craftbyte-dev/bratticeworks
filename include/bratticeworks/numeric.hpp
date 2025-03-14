#pragma once

#include <functional>
#include <optional>
#include <span>
#include <vector>

/// The few numerical methods the rest of the library leans on.
namespace bw::numeric {

/// Solves the square system A x = b by Gaussian elimination with partial pivoting. A is given
/// row by row. Returns nothing when the matrix is singular to working precision.
std::optional<std::vector<double>> solve(std::vector<std::vector<double>> a, std::vector<double> b);

/// The least squares polynomial of the given degree through the points, lowest power first.
/// The x values are scaled internally so that large quantities do not ruin the conditioning.
/// Throws bw::InputError when there are too few distinct points for the degree.
std::vector<double> polyfit(std::span<const double> x, std::span<const double> y, int degree);

/// The polynomial, lowest power first, at x.
double polyval(std::span<const double> coefficients, double x);

/// Its derivative at x.
double polyslope(std::span<const double> coefficients, double x);

/// A root of f between lo and hi, where f changes sign, to within the tolerance on x.
/// Returns nothing when f has the same sign at both ends.
std::optional<double> bisect(const std::function<double(double)>& f, double lo, double hi,
                             double tolerance = 1e-10);

/// The x in [lo, hi] at which a function with a single minimum there is least, by golden
/// section search.
double golden_minimum(const std::function<double(double)>& f, double lo, double hi,
                      double tolerance = 1e-8);

}  // namespace bw::numeric
