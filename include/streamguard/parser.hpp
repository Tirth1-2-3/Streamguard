#pragma once

#include <string>

#include "streamguard/ast.hpp"

namespace streamguard {

[[nodiscard]] NodePtr parse_pattern(const std::string &pattern);

}  // namespace streamguard

