#include "bratticeworks/air.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "bratticeworks/error.hpp"

namespace air = bw::air;
using Catch::Approx;

TEST_CASE("saturation vapour pressure follows the steam tables closely", "[air]") {
    CHECK(air::saturation_pressure(0.0) == Approx(610.6));
    // The tables give 2339 Pa at 20 C and 4246 Pa at 30 C.
    CHECK(air::saturation_pressure(20.0) == Approx(2339.0).epsilon(2e-3));
    CHECK(air::saturation_pressure(30.0) == Approx(4246.0).epsilon(3e-3));
    CHECK(air::saturation_pressure(35.0) > air::saturation_pressure(34.0));
}

TEST_CASE("the dew point inverts the saturation pressure", "[air]") {
    for (double t : {-5.0, 0.0, 12.5, 28.0, 41.0}) {
        CHECK(air::dew_point(air::saturation_pressure(t)) == Approx(t).margin(1e-9));
    }
}

TEST_CASE("a psychrometer reading gives the state of the air", "[air]") {
    // A typical intake in summer: 100 kPa, 25 C dry bulb, 20 C wet bulb.
    auto s = air::from_psychrometer(100000.0, 25.0, 20.0);
    CHECK(s.vapour_pressure == Approx(2337.3 - 322.0).epsilon(1e-3));
    CHECK(s.relative_humidity == Approx(0.636).epsilon(2e-3));
    CHECK(s.moisture_content == Approx(0.01279).epsilon(2e-3));
    CHECK(s.density == Approx(1.1596).epsilon(1e-3));
    CHECK(s.dew_point < s.wet_bulb);
    CHECK(s.wet_bulb < s.dry_bulb);
    CHECK(s.enthalpy == Approx(1005.0 * 25 + s.moisture_content * (2501000.0 + 1880.0 * 25)));
}

TEST_CASE("saturated air has its wet bulb at the dry bulb", "[air]") {
    auto s = air::from_psychrometer(110000.0, 31.0, 31.0);
    CHECK(s.relative_humidity == Approx(1.0));
    CHECK(s.dew_point == Approx(31.0).margin(1e-9));
}

TEST_CASE("humid air is lighter than dry air at the same pressure and temperature", "[air]") {
    double dry = air::dry_density(101325.0, 20.0);
    CHECK(dry == Approx(1.2041).epsilon(1e-3));
    CHECK(air::density(101325.0, 20.0, 2000.0) < dry);
    CHECK(air::moisture_content(101325.0, 0.0) == 0.0);
    CHECK(air::enthalpy(0.0, 0.0) == 0.0);
}

TEST_CASE("relative humidity is turned back into a wet bulb", "[air]") {
    auto read = air::from_psychrometer(95000.0, 32.0, 27.5);
    auto back = air::from_humidity(95000.0, 32.0, read.relative_humidity);
    CHECK(back.wet_bulb == Approx(27.5).margin(1e-6));
    CHECK(back.density == Approx(read.density));
    auto dry = air::from_humidity(95000.0, 32.0, 0.0);
    CHECK(dry.wet_bulb < 20.0);
    CHECK(dry.moisture_content == 0.0);
}

TEST_CASE("impossible readings are refused", "[air]") {
    CHECK_THROWS_AS(air::from_psychrometer(100000.0, 20.0, 21.0), bw::InputError);
    CHECK_THROWS_AS(air::from_psychrometer(0.0, 20.0, 15.0), bw::InputError);
    CHECK_THROWS_AS(air::from_psychrometer(-5.0, 20.0, 15.0), bw::InputError);
    // So dry a reading would need a negative vapour pressure.
    CHECK_THROWS_AS(air::from_psychrometer(100000.0, 40.0, 5.0), bw::InputError);
    CHECK_THROWS_AS(air::from_humidity(100000.0, 20.0, 1.5), bw::InputError);
    CHECK_THROWS_AS(air::from_humidity(100000.0, 20.0, -0.1), bw::InputError);
}

TEST_CASE("the dry bulb comes back from enthalpy and moisture", "[air]") {
    auto s = air::from_psychrometer(100000.0, 27.0, 21.0);
    CHECK(air::dry_bulb_from(s.enthalpy, s.moisture_content) == Approx(27.0).margin(1e-9));
}

TEST_CASE("airstreams mix by mass", "[air]") {
    auto cold = air::from_psychrometer(101000.0, 10.0, 7.0);
    auto warm = air::from_psychrometer(101000.0, 30.0, 25.0);
    // Equal streams of the same air give that air back.
    auto same = air::mix({{20.0, cold}, {20.0, cold}});
    CHECK(same.dry_bulb == Approx(10.0).margin(1e-6));
    CHECK(same.wet_bulb == Approx(7.0).margin(1e-4));
    CHECK(same.moisture_content == Approx(cold.moisture_content));
    // Unequal streams land nearer the larger one.
    auto m = air::mix({{30.0, cold}, {10.0, warm}});
    CHECK(m.dry_bulb > 10.0);
    CHECK(m.dry_bulb < 20.0);
    CHECK(m.moisture_content > cold.moisture_content);
    CHECK(m.moisture_content < warm.moisture_content);
    CHECK(m.wet_bulb <= m.dry_bulb);
    // Enthalpy is conserved: the mixture holds what the streams brought.
    double mc = 30.0 * cold.density / (1 + cold.moisture_content);
    double mw = 10.0 * warm.density / (1 + warm.moisture_content);
    CHECK(m.enthalpy == Approx((mc * cold.enthalpy + mw * warm.enthalpy) / (mc + mw)));
}

TEST_CASE("mixing needs air to mix", "[air]") {
    auto a = air::from_psychrometer(101000.0, 10.0, 7.0);
    CHECK_THROWS_AS(air::mix({}), bw::InputError);
    CHECK_THROWS_AS(air::mix({{0.0, a}}), bw::InputError);
    // Two saturated streams far apart in temperature mix to a mist, held at saturation.
    auto hot = air::from_psychrometer(101000.0, 40.0, 40.0);
    auto chill = air::from_psychrometer(101000.0, 2.0, 2.0);
    auto mist = air::mix({{10.0, hot}, {10.0, chill}});
    CHECK(mist.relative_humidity == Approx(1.0));
}
