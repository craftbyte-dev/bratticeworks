#include <fstream>

#include "bratticeworks/error.hpp"
#include "bratticeworks/schematic.hpp"
#include "commands.hpp"

namespace bw::cli {

int schematic_command(Args& args, Streams& io) {
    bool unsolved = args.flag("unsolved");
    bool down = args.flag("down");
    auto out_file = args.option("out");
    auto files = args.finish(1, 1);
    auto n = load_network(files[0], io);
    SchematicStyle style;
    style.left_to_right = !down;
    std::optional<Solution> s;
    if (!unsolved) {
        s = solved(n);
    }
    if (out_file) {
        std::ofstream file(*out_file, std::ios::binary);
        if (!file) {
            throw InputError("cannot write " + *out_file);
        }
        write_schematic(n, s ? &*s : nullptr, file, style);
        return 0;
    }
    write_schematic(n, s ? &*s : nullptr, io.out, style);
    return 0;
}

}  // namespace bw::cli
