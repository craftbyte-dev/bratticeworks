#pragma once

/// The size an airway should be driven to: big enough that the fan power it costs each year is
/// not wasted, small enough that the excavation is not either. A larger airway costs more to
/// drive, once, and less to ventilate, every year.
namespace bw::economics {

/// The prices and terms the comparison is made on.
struct Costs {
    double excavation = 80.0;     ///< per m^3 of rock taken out
    double interest = 0.08;       ///< a year, as a fraction
    int years = 15;               ///< the life of the airway
    double energy = 0.12;         ///< per kWh at the fan motor
    double hours = 8760.0;        ///< a year the fans run
    double fan_efficiency = 0.7;  ///< air power over power drawn
};

/// The shape the airway will be driven to.
struct Shape {
    bool circular = false;  ///< a raise or shaft; otherwise a rectangular drive
    double aspect = 1.0;    ///< width over height of a rectangular drive
};

/// What an airway of a size costs.
struct Option {
    double area = 0;        ///< m^2
    double perimeter = 0;   ///< m
    double resistance = 0;  ///< N s^2/m^8
    double pressure = 0;    ///< Pa
    double air_power = 0;   ///< kW
    double capital = 0;     ///< a year, the excavation spread over the airway's life
    double operating = 0;   ///< a year, the energy the fans draw
    double total() const { return capital + operating; }
};

/// The share of a sum that pays it back with interest in equal yearly amounts over the years.
double capital_recovery(double interest, int years);

/// The cost of an airway of an area carrying a quantity.
Option cost(double area, double quantity, double length, double friction_factor, const Shape& shape,
            const Costs& costs);

/// The area of least total cost between the two areas given, by golden section search. Throws
/// bw::InputError for a quantity, length, friction factor or range that cannot be used.
Option optimum(double quantity, double length, double friction_factor, const Shape& shape,
               const Costs& costs, double smallest = 1.0, double largest = 200.0);

}  // namespace bw::economics
