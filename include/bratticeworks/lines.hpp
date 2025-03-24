#pragma once

#include <filesystem>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

namespace bw::text {

/// One line of a document with its number, counted from 1, and without its line ending.
struct Line {
    int number;
    std::string_view text;
};

/// The lines of a document. A leading byte order mark is dropped and a carriage return before
/// each newline is left for trim to remove, so files saved on Windows read like any other. The
/// views point into `all`, which must outlive them.
std::vector<Line> lines(std::string_view all);

/// The whole of a stream.
std::string read_all(std::istream& in);

/// The whole of a file, read as bytes. Throws InputError when it cannot be opened.
std::string read_file(const std::filesystem::path& path);

}  // namespace bw::text
