#include "bratticeworks/duct.hpp"

#include <cmath>
#include <numbers>
#include <vector>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "bratticeworks/error.hpp"

using bw::duct::Duct;
using Catch::Approx;

namespace {

Duct tight(double length = 500.0) {
    Duct d;
    d.length = length;
    d.diameter = 0.9;
    return d;
}

Duct leaky(double length = 500.0) {
    Duct d = tight(length);
    d.leakage = 0.05;
    return d;
}

/// An auxiliary fan whose curve is exactly p = 3000 - 20 Q^2.
bw::FanCurve auxiliary(double top = 3000.0) {
    std::vector<bw::FanPoint> pts;
    for (double q : {2.0, 4.0, 6.0, 8.0, 10.0, 12.0}) {
        pts.push_back({q, top - 20.0 * q * q, std::nullopt});
    }
    return bw::FanCurve::fit(pts, 2);
}

}  // namespace

TEST_CASE("a duct's friction follows the Atkinson equation", "[duct]") {
    double a = std::numbers::pi * 0.81 / 4;
    double per = std::numbers::pi * 0.9;
    CHECK(bw::duct::resistance(tight()) == Approx(0.0037 * 500 * per / (a * a * a)));
    CHECK(bw::duct::resistance(tight(1000.0)) == Approx(2 * bw::duct::resistance(tight())));
}

TEST_CASE("a tight duct delivers all its air and loses the outlet velocity", "[duct]") {
    auto duty = bw::duct::for_face(tight(), 5.0);
    double a = std::numbers::pi * 0.81 / 4;
    double v = 5.0 / a;
    CHECK(duty.fan_quantity == Approx(5.0));
    CHECK(duty.efficiency() == Approx(1.0));
    CHECK(duty.fan_pressure ==
          Approx(bw::duct::resistance(tight()) * 25.0 + 0.6 * v * v).epsilon(1e-9));
    // A joint every 10 m: the fan, 49 joints and the outlet.
    REQUIRE(duty.stations.size() == 51);
    CHECK(duty.stations.front().distance == 0.0);
    CHECK(duty.stations.back().distance == 500.0);
    CHECK(duty.stations.back().pressure == Approx(0.6 * v * v));
}

TEST_CASE("a leaky duct needs more air at the fan than reaches the face", "[duct]") {
    auto duty = bw::duct::for_face(leaky(), 5.0);
    CHECK(duty.fan_quantity > 5.0);
    CHECK(duty.efficiency() < 1.0);
    CHECK(duty.efficiency() > 0.5);
    // The air and the pressure both fall along the duct.
    for (std::size_t i = 1; i < duty.stations.size(); ++i) {
        CHECK(duty.stations[i].quantity <= duty.stations[i - 1].quantity);
        CHECK(duty.stations[i].pressure < duty.stations[i - 1].pressure);
    }
    // A longer duct leaks a larger share.
    CHECK(bw::duct::for_face(leaky(1000.0), 5.0).efficiency() < duty.efficiency());
    // Leaking costs pressure as well as air.
    CHECK(duty.fan_pressure > bw::duct::for_face(tight(), 5.0).fan_pressure);
}

TEST_CASE("a duct that is not a whole number of joints long", "[duct]") {
    auto duty = bw::duct::for_face(tight(205.0), 5.0);
    REQUIRE(duty.stations.size() == 22);
    CHECK(duty.stations[0].distance == 0.0);
    CHECK(duty.stations[1].distance == Approx(5.0));
    // The short piece still carries its share of friction.
    double v = 5.0 / (std::numbers::pi * 0.81 / 4);
    CHECK(duty.fan_pressure ==
          Approx(bw::duct::resistance(tight(205.0)) * 25.0 + 0.6 * v * v).epsilon(1e-9));
}

TEST_CASE("an auxiliary fan settles where its curve meets the duct", "[duct]") {
    auto fan = auxiliary();
    auto duty = bw::duct::with_fan(tight(), fan);
    double a = std::numbers::pi * 0.81 / 4;
    double k = bw::duct::resistance(tight()) + 0.6 / (a * a);
    CHECK(duty.fan_quantity == Approx(std::sqrt(3000.0 / (20.0 + k))).epsilon(1e-6));
    CHECK(duty.fan_pressure == Approx(fan.pressure(duty.fan_quantity)).epsilon(1e-6));
    auto through_leaks = bw::duct::with_fan(leaky(), fan);
    CHECK(through_leaks.face_quantity < duty.face_quantity);
    CHECK(through_leaks.fan_quantity > through_leaks.face_quantity);
}

TEST_CASE("a fan pushed into stall by a long thin duct is refused", "[duct]") {
    std::vector<bw::FanPoint> pts;
    for (double q : {1.0, 2.0, 4.0, 6.0, 8.0, 10.0}) {
        pts.push_back({q, 2000 + 400 * q - 50 * q * q, std::nullopt});
    }
    auto fan = bw::FanCurve::fit(pts, 2);
    Duct thin = tight(3000.0);
    thin.diameter = 0.45;
    CHECK_THROWS_WITH(bw::duct::with_fan(thin, fan),
                      Catch::Matchers::ContainsSubstring("would be stalled"));
    CHECK_THROWS_AS(bw::duct::with_fan(tight(), auxiliary(-10.0)), bw::InputError);
}

TEST_CASE("ducts that cannot be hung are refused", "[duct]") {
    Duct d = tight();
    d.diameter = 0;
    CHECK_THROWS_AS(bw::duct::resistance(d), bw::InputError);
    d = tight();
    d.leakage = -0.1;
    CHECK_THROWS_AS(bw::duct::for_face(d, 5.0), bw::InputError);
    d = tight();
    d.joint_spacing = 0;
    CHECK_THROWS_AS(bw::duct::for_face(d, 5.0), bw::InputError);
    CHECK_THROWS_AS(bw::duct::for_face(tight(), 0.0), bw::InputError);
    bw::duct::Duty none;
    CHECK(none.efficiency() == 0.0);
}
