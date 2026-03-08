#pragma once

#include <stdexcept>
#include <string>

namespace streamguard {

class Error : public std::runtime_error {
public:
  using std::runtime_error::runtime_error;
};

class RegexError : public Error {
public:
  RegexError(std::size_t position, const std::string &message);
  [[nodiscard]] std::size_t position() const noexcept { return position_; }

private:
  std::size_t position_;
};

class RulesError : public Error {
public:
  using Error::Error;
};

class CliError : public Error {
public:
  using Error::Error;
};

}  // namespace streamguard

