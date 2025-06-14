#include "bratticeworks/fan.hpp"

#include <cmath>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"
#include "support.hpp"

using bw::FanCurve;
using bw::FanPoint;
using Catch::Approx;

using support::main_fan_points;

TEST_CASE("a fan curve is fitted to the manufacturer's points", "[fan]") {
    auto c = FanCurve::fit(main_fan_points());
    CHECK(c.pressure(100) == Approx(3000.0));
    CHECK(c.pressure(200) == Approx(2000.0));
    CHECK(c.slope(200) == Approx(-20.0));
    CHECK(c.rms_error() < 1e-6);
    // The points come back sorted by quantity.
    CHECK(c.min_quantity() == 40);
    CHECK(c.max_quantity() == 240);
    CHECK(c.points().front().quantity == 40);
}

TEST_CASE("the stall point is the peak of the pressure curve", "[fan]") {
    auto c = FanCurve::fit(main_fan_points());
    CHECK(c.stall_quantity() == Approx(100.0).margin(0.5));
    // A curve that falls all the way across has its stall point at its first point.
    std::vector<FanPoint> falling{{50, 1500, {}}, {100, 1200, {}}, {150, 700, {}}};
    CHECK(FanCurve::fit(falling, 2).stall_quantity() == 50);
}

TEST_CASE("the fan meets the system where the curves cross", "[fan]") {
    auto c = FanCurve::fit(main_fan_points());
    // 2000 + 20Q - 0.1Q^2 = 0.05 Q^2 at Q = 200.
    auto q = c.operating_point(0.05);
    REQUIRE(q.has_value());
    CHECK(*q == Approx(200.0));
    // A system stiffer than the fan can push on the stable side of its peak.
    CHECK_FALSE(c.operating_point(0.5).has_value());
    // With no resistance at all the fan runs at free delivery, where its pressure falls to zero.
    CHECK(c.operating_point(0.0) == Approx(100.0 + std::sqrt(30000.0)));
    // A curve that still has pressure at twice its last point never meets an open system.
    std::vector<FanPoint> strong{{50, 3000, {}}, {100, 2900, {}}, {150, 2800, {}}};
    CHECK_FALSE(FanCurve::fit(strong, 1).operating_point(0.0).has_value());
    CHECK_THROWS_AS(c.operating_point(-1.0), bw::InputError);
}

TEST_CASE("power and efficiency come from the power curve", "[fan]") {
    auto c = FanCurve::fit(main_fan_points());
    CHECK(c.power(200) == Approx(600.0));
    // 2000 Pa at 200 m^3/s is 400 kW of air power.
    CHECK(c.efficiency(200) == Approx(400.0 / 600.0));
    std::vector<FanPoint> bare{{50, 1500, {}}, {100, 1200, {}}, {150, 700, {}}};
    auto b = FanCurve::fit(bare, 2);
    CHECK_FALSE(b.power(100).has_value());
    CHECK_FALSE(b.efficiency(100).has_value());
}

TEST_CASE("the fan laws scale the curve", "[fan]") {
    auto c = FanCurve::fit(main_fan_points());
    auto slow = c.scaled(0.9, 1.2);
    CHECK(slow.speed_ratio() == Approx(0.9));
    // Quantity with speed, pressure with its square, power with its cube.
    CHECK(slow.pressure(90) == Approx(0.81 * 3000.0));
    CHECK(slow.power(180) == Approx(0.729 * 600.0));
    CHECK(slow.efficiency(180) == Approx(*c.efficiency(200)));
    CHECK(slow.operating_point(0.05) == Approx(180.0));
    CHECK(slow.max_quantity() == Approx(216.0));
    // Thinner air lowers pressure and power in proportion.
    auto thin = c.scaled(1.0, 1.0);
    CHECK(thin.density() == 1.0);
    CHECK(thin.pressure(100) == Approx(2500.0));
    CHECK(thin.power(200) == Approx(500.0));
    // Scaling twice compounds the speeds.
    CHECK(slow.scaled(0.9, 1.2).speed_ratio() == Approx(0.81));
    CHECK_THROWS_AS(c.scaled(0.0, 1.2), bw::InputError);
    CHECK_THROWS_AS(c.scaled(1.0, -1.0), bw::InputError);
}

TEST_CASE("unusable fan curves are refused", "[fan]") {
    std::vector<FanPoint> two{{50, 1500, {}}, {100, 1200, {}}};
    CHECK_THROWS_AS(FanCurve::fit(two, 3), bw::InputError);
    std::vector<FanPoint> negative{{-5, 1500, {}}, {50, 1200, {}}, {100, 800, {}}};
    CHECK_THROWS_AS(FanCurve::fit(negative, 2), bw::InputError);
    std::vector<FanPoint> flat{{50, 0, {}}, {100, -10, {}}, {150, -20, {}}};
    CHECK_THROWS_AS(FanCurve::fit(flat, 2), bw::InputError);
    std::vector<FanPoint> mixed{{50, 1500, 100.0}, {100, 1200, {}}, {150, 700, 150.0}};
    CHECK_THROWS_AS(FanCurve::fit(mixed, 2), bw::InputError);
    std::vector<FanPoint> ok{{50, 1500, {}}, {100, 1200, {}}, {150, 700, {}}};
    CHECK_THROWS_AS(FanCurve::fit(ok, 2, 0.0), bw::InputError);
}

TEST_CASE("fans in series add their pressures", "[fan]") {
    auto a = FanCurve::fit(main_fan_points());
    auto both = bw::series(a, a);
    CHECK(both.pressure(150) == Approx(2 * a.pressure(150)).epsilon(1e-6));
    CHECK(both.power(150) == Approx(2 * *a.power(150)).epsilon(1e-6));
    CHECK(both.min_quantity() == Approx(40.0));
    CHECK(both.max_quantity() == Approx(240.0));
    // Against the same mine two fans in series give more air than one, but not twice as much.
    double one = *a.operating_point(0.05);
    double two = *both.operating_point(0.05);
    CHECK(two > one);
    CHECK(two < 2 * one);
    std::vector<FanPoint> small{{1, 500, {}}, {5, 400, {}}, {10, 200, {}}};
    CHECK_THROWS_AS(bw::series(a, FanCurve::fit(small, 2)), bw::InputError);
}

TEST_CASE("fans in parallel add their quantities", "[fan]") {
    auto a = FanCurve::fit(main_fan_points());
    auto pair = bw::parallel(a, a);
    // At 2000 Pa one fan passes 200 m^3/s; two side by side pass 400.
    double q = 400.0;
    CHECK(pair.pressure(q) == Approx(2000.0).epsilon(1e-3));
    // Against a light system two fans in parallel give more air than one.
    CHECK(*pair.operating_point(0.01) > *a.operating_point(0.01));
    std::vector<FanPoint> weak{{10, 300, {}}, {20, 250, {}}, {30, 150, {}}};
    CHECK_THROWS_AS(bw::parallel(a, FanCurve::fit(weak, 2)), bw::InputError);
}

TEST_CASE("the speed for a duty follows the fan laws", "[fan]") {
    auto c = FanCurve::fit(main_fan_points());
    // The curve itself passes 200 m^3/s at 2000 Pa.
    CHECK(c.speed_for(200, 2000) == Approx(1.0).epsilon(1e-9));
    // A duty on the same system line at nine tenths of the quantity needs nine tenths the speed.
    CHECK(c.speed_for(180, 2000 * 0.81) == Approx(0.9).epsilon(1e-9));
    auto ratio = c.speed_for(230, 2600);
    REQUIRE(ratio.has_value());
    CHECK(c.scaled(*ratio, 1.2).pressure(230) == Approx(2600).epsilon(1e-6));
    // A system so stiff the fan would be stalled at any speed.
    CHECK_FALSE(c.speed_for(20, 3000).has_value());
    CHECK_THROWS_AS(c.speed_for(0, 2000), bw::InputError);
    CHECK_THROWS_AS(c.speed_for(200, -5), bw::InputError);
}
