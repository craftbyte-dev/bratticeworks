#include "bratticeworks/lines.hpp"

#include <array>
#include <fstream>

#include "bratticeworks/error.hpp"

namespace bw::text {

std::vector<Line> lines(std::string_view all) {
    if (all.size() >= 3 && static_cast<unsigned char>(all[0]) == 0xEF &&
        static_cast<unsigned char>(all[1]) == 0xBB && static_cast<unsigned char>(all[2]) == 0xBF) {
        all.remove_prefix(3);
    }
    std::vector<Line> out;
    int number = 0;
    std::size_t start = 0;
    while (start < all.size()) {
        auto end = all.find('\n', start);
        if (end == std::string_view::npos) {
            end = all.size();
        }
        out.push_back({++number, all.substr(start, end - start)});
        start = end + 1;
    }
    return out;
}

std::string read_all(std::istream& in) {
    // Read in blocks rather than through stream iterators, which optimising builds of GCC take
    // for a possible null dereference.
    std::string out;
    std::array<char, 8192> block{};
    while (in.read(block.data(), static_cast<std::streamsize>(block.size())) || in.gcount() > 0) {
        out.append(block.data(), static_cast<std::size_t>(in.gcount()));
    }
    return out;
}

std::string read_file(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw InputError("cannot open " + path.string());
    }
    return read_all(in);
}

}  // namespace bw::text
