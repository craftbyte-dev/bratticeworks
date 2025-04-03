#pragma once

#include <optional>
#include <ostream>
#include <string>
#include <string_view>
#include <vector>

namespace bw {

/// Writes JSON to a stream as it goes, indented by two spaces. Keys and values are checked
/// against the nesting: a key outside an object, a value without a key inside one, or closing
/// the wrong bracket throws std::logic_error, since that is a mistake in the caller.
class JsonWriter {
  public:
    explicit JsonWriter(std::ostream& out) : out_(out) {}

    JsonWriter& begin_object();
    JsonWriter& end_object();
    JsonWriter& begin_array();
    JsonWriter& end_array();

    JsonWriter& key(std::string_view k);

    JsonWriter& value(std::string_view s);
    JsonWriter& value(const char* s) { return value(std::string_view(s)); }
    JsonWriter& value(const std::string& s) { return value(std::string_view(s)); }
    /// A number in the shortest form that reads back to the same double; NaN and infinities,
    /// which JSON cannot hold, become null.
    JsonWriter& value(double d);
    JsonWriter& value(int i);
    JsonWriter& value(bool b);
    JsonWriter& null();

    /// A value that may be missing, written as null when it is.
    JsonWriter& value(const std::optional<double>& d);

    /// Shorthands for a key followed by its value.
    template <typename T>
    JsonWriter& field(std::string_view k, const T& v) {
        key(k);
        return value(v);
    }

    /// Ends the document with a newline. Throws std::logic_error if a bracket is still open.
    void finish();

  private:
    enum class Frame { object, array };
    void before_value();
    void newline();

    std::ostream& out_;
    std::vector<Frame> stack_;
    std::vector<bool> first_;
    bool have_key_ = false;
};

/// A string with JSON escapes, without the quotes.
std::string json_escape(std::string_view s);

}  // namespace bw
