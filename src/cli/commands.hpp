#pragma once

#include <string_view>

#include "args.hpp"
#include "common.hpp"

namespace bw::cli {

/// A subcommand of the bratticeworks program.
struct Command {
    std::string_view name;
    std::string_view summary;
    std::string_view usage;
    /// What the command prints and what each option does, shown by --help.
    std::string_view details;
    int (*run)(Args&, Streams&);
};

int air_command(Args& args, Streams& io);
int calibrate_command(Args& args, Streams& io);
int check_command(Args& args, Streams& io);
int diesel_command(Args& args, Streams& io);
int duct_command(Args& args, Streams& io);
int fan_command(Args& args, Streams& io);
int fumes_command(Args& args, Streams& io);
int ladder_command(Args& args, Streams& io);
int methane_command(Args& args, Streams& io);
int mix_command(Args& args, Streams& io);
int scenario_command(Args& args, Streams& io);
int schematic_command(Args& args, Streams& io);
int sensitivity_command(Args& args, Streams& io);
int size_command(Args& args, Streams& io);
int solve_command(Args& args, Streams& io);
int summary_command(Args& args, Streams& io);
int survey_command(Args& args, Streams& io);

}  // namespace bw::cli
