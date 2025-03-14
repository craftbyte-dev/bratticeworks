#include "bratticeworks/numeric.hpp"

#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

namespace numeric = bw::numeric;
using Catch::Approx;

TEST_CASE("linear systems are solved with pivoting", "[numeric]") {
    // The first pivot is zero, so the rows must be swapped.
    auto x = numeric::solve({{0, 2, 1}, {1, 1, 1}, {2, 1, 3}}, {7, 6, 13});
    REQUIRE(x.has_value());
    CHECK((*x)[0] == Approx(1.0));
    CHECK((*x)[1] == Approx(2.0));
    CHECK((*x)[2] == Approx(3.0));
    CHECK_FALSE(numeric::solve({{1, 2}, {2, 4}}, {3, 6}).has_value());
    CHECK_FALSE(numeric::solve({{0, 0}, {0, 0}}, {0, 0}).has_value());
}

TEST_CASE("a polynomial fit recovers an exact curve", "[numeric]") {
    std::vector<double> x{40, 80, 120, 160, 200, 240};
    std::vector<double> y;
    for (double v : x) {
        y.push_back(2000 + 20 * v - 0.1 * v * v + 0.0001 * v * v * v);
    }
    auto c = numeric::polyfit(x, y, 3);
    REQUIRE(c.size() == 4);
    CHECK(c[0] == Approx(2000.0));
    CHECK(c[1] == Approx(20.0));
    CHECK(c[2] == Approx(-0.1));
    CHECK(c[3] == Approx(0.0001));
    CHECK(numeric::polyval(c, 100) == Approx(2000 + 2000 - 1000 + 100));
}

TEST_CASE("a straight line through scattered points", "[numeric]") {
    std::vector<double> x{0, 1, 2, 3};
    std::vector<double> y{1, 3, 5, 9};
    auto c = numeric::polyfit(x, y, 1);
    CHECK(c[0] == Approx(0.6));
    CHECK(c[1] == Approx(2.6));
}

TEST_CASE("a fit needs enough distinct points", "[numeric]") {
    std::vector<double> x{10, 10, 20};
    std::vector<double> y{1, 2, 3};
    CHECK_THROWS_AS(numeric::polyfit(x, y, 2), bw::InputError);
    CHECK_THROWS_AS(numeric::polyfit(x, std::vector<double>{1, 2}, 1), bw::InputError);
    CHECK_THROWS_AS(numeric::polyfit(x, y, -1), bw::InputError);
    std::vector<double> zeros{0, 0};
    std::vector<double> two{4, 4};
    CHECK(numeric::polyfit(zeros, two, 0)[0] == Approx(4.0));
}

TEST_CASE("polynomials and their slopes", "[numeric]") {
    std::vector<double> c{1, -2, 3};
    CHECK(numeric::polyval(c, 2) == Approx(9.0));
    CHECK(numeric::polyslope(c, 2) == Approx(10.0));
    CHECK(numeric::polyval(std::vector<double>{}, 5) == 0.0);
    CHECK(numeric::polyslope(std::vector<double>{7}, 5) == 0.0);
}

TEST_CASE("bisection finds a bracketed root", "[numeric]") {
    auto r = numeric::bisect([](double x) { return x * x - 2; }, 0, 2);
    REQUIRE(r.has_value());
    CHECK(*r == Approx(std::sqrt(2.0)).margin(1e-9));
    CHECK(numeric::bisect([](double x) { return x; }, 0, 1) == 0.0);
    CHECK(numeric::bisect([](double x) { return x - 1; }, 0, 1) == 1.0);
    CHECK_FALSE(numeric::bisect([](double x) { return x * x + 1; }, -1, 1).has_value());
}

TEST_CASE("golden section finds the minimum of a valley", "[numeric]") {
    double m = numeric::golden_minimum([](double x) { return (x - 3.2) * (x - 3.2) + 1; }, 0, 10);
    CHECK(m == Approx(3.2).margin(1e-6));
    double edge = numeric::golden_minimum([](double x) { return x; }, 2, 5);
    CHECK(edge == Approx(2.0).margin(1e-6));
}
