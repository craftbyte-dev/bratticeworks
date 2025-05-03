#include <format>

#include "bratticeworks/duct.hpp"
#include "bratticeworks/table.hpp"
#include "commands.hpp"

namespace bw::cli {

int duct_command(Args& args, Streams& io) {
    duct::Duct d;
    d.length = required(args, "length");
    d.diameter = required(args, "diameter");
    d.friction_factor = args.number("k").value_or(d.friction_factor);
    d.joint_spacing = args.number("joints").value_or(d.joint_spacing);
    d.leakage = args.number("leakage").value_or(d.leakage);
    d.density = args.number("density").value_or(d.density);
    auto face = args.number("face");
    auto fan_file = args.option("fan");
    double every = args.number("every").value_or(50.0);
    args.finish(0, 0);
    if (face.has_value() == fan_file.has_value()) {
        throw UsageError("give either --face or --fan");
    }
    if (!(every > 0)) {
        throw UsageError("--every must be a positive number of metres");
    }
    auto duty = face ? duct::for_face(d, *face) : duct::with_fan(d, load_fan(*fan_file, io));
    io.out << std::format(
        "{:.0f} m of {:.2f} m duct: the fan passes {:.2f} m3/s at {:.0f} Pa and "
        "{:.2f} m3/s reaches the face, {:.1f}% of it\n\n",
        d.length, d.diameter, duty.fan_quantity, duty.fan_pressure, duty.face_quantity,
        duty.efficiency() * 100.0);
    Table t;
    t.column("m from fan").column("m3/s").column("Pa");
    double next = 0;
    for (std::size_t i = 0; i < duty.stations.size(); ++i) {
        const auto& s = duty.stations[i];
        if (s.distance + 1e-9 >= next || i + 1 == duty.stations.size()) {
            t.row({fixed(s.distance, 0), fixed(s.quantity, 2), fixed(s.pressure, 0)});
            next = s.distance + every;
        }
    }
    t.print(io.out);
    return 0;
}

}  // namespace bw::cli
