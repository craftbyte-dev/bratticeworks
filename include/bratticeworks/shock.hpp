#pragma once

#include <string>
#include <string_view>

/// Shock losses: the pressure lost where the flow is disturbed rather than where it rubs. Each
/// is a factor X on the velocity pressure, turned into a resistance of X rho / (2 A^2) so it adds
/// to the frictional resistance of the airway it sits in.
namespace bw::shock {

/// A bend: the angle turned through, in degrees, and the radius of the centre line over the
/// width of the airway. A sharp corner has a radius ratio of zero.
double bend(double degrees, double radius_over_width);

/// A sudden enlargement from one area to a larger one, referred to the smaller (upstream) area.
double expansion(double from_area, double to_area);

/// A sudden narrowing from one area to a smaller one, referred to the smaller (downstream) area.
double contraction(double from_area, double to_area);

/// Air entering an airway from open air or a larger space with a square edge.
inline constexpr double entry = 0.5;

/// Air leaving an airway to atmosphere: the whole velocity pressure is lost.
inline constexpr double exit = 1.0;

/// An object standing in the airway, such as a mine car or a transformer: its frontal area, the
/// area of the airway, and its drag coefficient.
double obstruction(double object_area, double airway_area, double drag = 1.2);

/// The resistance, N s^2/m^8, of a shock factor at an area and density.
double resistance(double factor, double area, double density = 1.2);

/// The length of airway with the given friction factor and section that loses as much as the
/// shock. Engineers often add this to an airway's length instead of carrying the shock apart.
double equivalent_length(double factor, double area, double perimeter, double friction_factor);

/// A shock written in a network file: "bend 90 0.5", "expansion 12 20", "contraction 20 12",
/// "entry", "exit" or "obstruction 3.5 18". Returns the factor and the area it refers to, which is
/// zero when the shock is referred to the airway's own area. Throws bw::InputError.
struct Parsed {
    double factor = 0;
    double area = 0;
    std::string description;
};
Parsed parse(std::string_view text);

}  // namespace bw::shock
