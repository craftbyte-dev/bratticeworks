#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// Small string helpers shared by the readers. None of them depend on the C locale.
namespace bw::text {

/// The view without leading and trailing spaces, tabs, carriage returns and newlines.
std::string_view trim(std::string_view s);

/// The line up to a '#' that starts a comment, trimmed.
std::string_view strip_comment(std::string_view line);

/// The whitespace separated fields of a line.
std::vector<std::string_view> fields(std::string_view s);

/// The pieces between separators, each trimmed. An empty input gives no pieces.
std::vector<std::string_view> split(std::string_view s, char separator);

/// ASCII case-insensitive equality.
bool iequals(std::string_view a, std::string_view b);

std::string lower(std::string_view s);
std::string upper(std::string_view s);

/// A finite decimal number filling the whole field, such as "12", "-3.5" or "1e3".
/// Hexadecimal, infinities, NaN, commas and trailing text are all refused.
std::optional<double> number(std::string_view s);

/// A whole number filling the whole field.
std::optional<int> integer(std::string_view s);

}  // namespace bw::text
