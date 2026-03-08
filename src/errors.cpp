#include "streamguard/errors.hpp"

namespace streamguard {

RegexError::RegexError(std::size_t position, const std::string &message)
    : Error("regex error at position " + std::to_string(position) + ": " + message),
      position_(position) {}

}  // namespace streamguard

