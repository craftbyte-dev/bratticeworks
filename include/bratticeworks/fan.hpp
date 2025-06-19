#pragma once

#include <optional>
#include <string>
#include <vector>

namespace bw {

/// One point read off a manufacturer's fan characteristic.
struct FanPoint {
    double quantity = 0;          ///< m^3/s
    double pressure = 0;          ///< fan total pressure, Pa
    std::optional<double> power;  ///< shaft power, kW, when the curve gives it
};

/// A fan characteristic: pressure, and optionally shaft power, against quantity, fitted by least
/// squares to the points read off the manufacturer's curve.
///
/// The fan laws scale a curve to another speed or air density: quantity goes with speed, pressure
/// with density and the square of speed, power with density and the cube of speed.
class FanCurve {
  public:
    /// Fits the points with a polynomial of the given degree; cubic is usual for an axial fan.
    /// The curve is quoted at the density given. Throws bw::InputError for fewer points than the
    /// degree needs, a negative quantity or a curve whose pressure never rises above zero.
    static FanCurve fit(std::vector<FanPoint> points, int degree = 3, double density = 1.2);

    /// The fan pressure at a quantity, at this curve's speed and density.
    double pressure(double quantity) const;

    /// The slope dp/dQ of the pressure curve.
    double slope(double quantity) const;

    /// Shaft power, kW, when the curve was given one.
    std::optional<double> power(double quantity) const;

    /// Air power over shaft power, between 0 and 1, when the curve was given power.
    std::optional<double> efficiency(double quantity) const;

    /// The quantities the manufacturer's points span; outside them the fit is extrapolated.
    double min_quantity() const;
    double max_quantity() const;

    /// The quantity at the peak of the pressure curve, below which an axial fan stalls. When
    /// the curve falls all the way across its points the lowest quantity is returned.
    double stall_quantity() const;

    /// The quantity at which the fan meets a system of the given resistance: the fan pressure
    /// equals R Q^2. Searches from the stall point out to twice the largest quantity on the
    /// curve. Returns nothing when the two do not cross there: a system too stiff for the fan
    /// to pass air on the stable side of its curve, or one so open the fan runs off its end.
    std::optional<double> operating_point(double resistance) const;

    /// The same fan at another speed and density, by the fan laws.
    FanCurve scaled(double speed_ratio, double density) const;

    /// The speed, as a ratio to this curve's, at which the fan passes a quantity at a pressure:
    /// the duty a new mine plan asks of it. Under the fan laws the system through the duty,
    /// p = R Q^2, meets the curve at every speed in proportion, so the ratio is the duty's
    /// quantity over the quantity at which this curve meets that system. Returns nothing when it
    /// never does on the stable side.
    std::optional<double> speed_for(double quantity, double pressure) const;

    /// The density the curve currently applies at.
    double density() const noexcept { return density_; }

    /// The density the manufacturer's points were given at.
    double rated_density() const noexcept { return base_density_; }

    /// The degree of the polynomial fitted to the pressures.
    int degree() const noexcept { return static_cast<int>(pressure_coef_.size()) - 1; }

    /// The speed relative to the speed the points were read at.
    double speed_ratio() const noexcept { return speed_; }

    /// The root mean square of the fit's pressure residuals at the given points, Pa.
    double rms_error() const noexcept { return rms_; }

    const std::vector<FanPoint>& points() const noexcept { return points_; }

  private:
    std::vector<FanPoint> points_;
    std::vector<double> pressure_coef_;
    std::vector<double> power_coef_;
    double base_density_ = 1.2;
    double density_ = 1.2;
    double speed_ = 1.0;
    double rms_ = 0;
};

/// Two fans one after the other in the same airway: at each quantity their pressures add. The
/// combined curve is fitted across the quantities both curves span. Throws bw::InputError when
/// they share none.
FanCurve series(const FanCurve& a, const FanCurve& b);

/// Two fans side by side drawing from the same airway: at each pressure their quantities add.
/// Each fan is taken on the stable side of its peak, and the combined curve is fitted across
/// the pressures both reach there.
FanCurve parallel(const FanCurve& a, const FanCurve& b);

/// A fan installed in the network.
struct Fan {
    std::string name;
    FanCurve curve;
};

}  // namespace bw
