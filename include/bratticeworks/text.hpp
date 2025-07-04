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

/// The values of a row of figures: split at commas when the row has any, as a row pasted from
/// a spreadsheet does, and otherwise at runs of whitespace. A trailing comma adds no value.
std::vector<std::string_view> row(std::string_view s);

/// The pieces between separators, each trimmed. An empty input gives no pieces.
std::vector<std::string_view> split(std::string_view s, char separator);

/// The whitespace separated tokens of a line, where a double quoted stretch, which may hold
/// spaces, belongs to the token it is part of and loses its quotes: `section="rect 5x4"` is the
/// one token `section=rect 5x4`. Throws bw::InputError for a quote that is never closed.
std::vector<std::string> tokens(std::string_view s);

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
