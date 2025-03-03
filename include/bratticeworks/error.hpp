#pragma once

#include <stdexcept>
#include <string>

namespace bw {

/// Input that cannot be understood: a network file, a survey sheet, a fan curve or a value on the
/// command line. When the input came from a file the error carries the line it was read from.
class InputError : public std::runtime_error {
  public:
    explicit InputError(const std::string& message, int line = 0)
        : std::runtime_error(line > 0 ? "line " + std::to_string(line) + ": " + message : message),
          line_(line) {}

    /// The line the input came from, or 0 when it did not come from a file.
    int line() const noexcept { return line_; }

  private:
    int line_;
};

/// A network that reads correctly but cannot be solved: no fan to drive it, a junction no airway
/// reaches, or iterations that do not settle.
class NetworkError : public std::runtime_error {
  public:
    explicit NetworkError(const std::string& message) : std::runtime_error(message) {}
};

}  // namespace bw
