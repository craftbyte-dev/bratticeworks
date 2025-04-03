#include "bratticeworks/json.hpp"

#include <cmath>
#include <format>
#include <stdexcept>

namespace bw {

std::string json_escape(std::string_view s) {
    std::string out;
    out.reserve(s.size());
    for (char c : s) {
        switch (c) {
            case '"':
                out += "\\\"";
                break;
            case '\\':
                out += "\\\\";
                break;
            case '\n':
                out += "\\n";
                break;
            case '\t':
                out += "\\t";
                break;
            case '\r':
                out += "\\r";
                break;
            default:
                if (static_cast<unsigned char>(c) < 0x20) {
                    out += std::format("\\u{:04x}", static_cast<unsigned>(c));
                } else {
                    out += c;
                }
        }
    }
    return out;
}

void JsonWriter::newline() {
    out_ << '\n' << std::string(stack_.size() * 2, ' ');
}

void JsonWriter::before_value() {
    if (stack_.empty()) {
        return;
    }
    if (stack_.back() == Frame::object) {
        if (!have_key_) {
            throw std::logic_error("a JSON value in an object needs a key");
        }
        have_key_ = false;
        return;
    }
    if (!first_.back()) {
        out_ << ',';
    }
    first_.back() = false;
    newline();
}

JsonWriter& JsonWriter::begin_object() {
    before_value();
    out_ << '{';
    stack_.push_back(Frame::object);
    first_.push_back(true);
    return *this;
}

JsonWriter& JsonWriter::begin_array() {
    before_value();
    out_ << '[';
    stack_.push_back(Frame::array);
    first_.push_back(true);
    return *this;
}

JsonWriter& JsonWriter::end_object() {
    if (stack_.empty() || stack_.back() != Frame::object || have_key_) {
        throw std::logic_error("no JSON object to close");
    }
    bool empty = first_.back();
    stack_.pop_back();
    first_.pop_back();
    if (!empty) {
        newline();
    }
    out_ << '}';
    return *this;
}

JsonWriter& JsonWriter::end_array() {
    if (stack_.empty() || stack_.back() != Frame::array) {
        throw std::logic_error("no JSON array to close");
    }
    bool empty = first_.back();
    stack_.pop_back();
    first_.pop_back();
    if (!empty) {
        newline();
    }
    out_ << ']';
    return *this;
}

JsonWriter& JsonWriter::key(std::string_view k) {
    if (stack_.empty() || stack_.back() != Frame::object || have_key_) {
        throw std::logic_error("a JSON key belongs in an object, before its value");
    }
    if (!first_.back()) {
        out_ << ',';
    }
    first_.back() = false;
    newline();
    out_ << '"' << json_escape(k) << "\": ";
    have_key_ = true;
    return *this;
}

JsonWriter& JsonWriter::value(std::string_view s) {
    before_value();
    out_ << '"' << json_escape(s) << '"';
    return *this;
}

JsonWriter& JsonWriter::value(double d) {
    if (!std::isfinite(d)) {
        return null();
    }
    before_value();
    // Integral values print without a fraction; others in the shortest form that reads back.
    if (d == std::floor(d) && std::abs(d) < 1e15) {
        out_ << std::format("{:.0f}", d == 0 ? 0.0 : d);
    } else {
        out_ << std::format("{}", d);
    }
    return *this;
}

JsonWriter& JsonWriter::value(int i) {
    before_value();
    out_ << i;
    return *this;
}

JsonWriter& JsonWriter::value(bool b) {
    before_value();
    out_ << (b ? "true" : "false");
    return *this;
}

JsonWriter& JsonWriter::null() {
    before_value();
    out_ << "null";
    return *this;
}

JsonWriter& JsonWriter::value(const std::optional<double>& d) {
    return d ? value(*d) : null();
}

void JsonWriter::finish() {
    if (!stack_.empty()) {
        throw std::logic_error("a JSON object or array is still open");
    }
    out_ << '\n';
}

}  // namespace bw
