#pragma once

#include <string_view>

namespace bw::cli {

/// The description of every file the program reads, shown by "help files".
std::string_view file_formats();

}  // namespace bw::cli
