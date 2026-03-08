#pragma once

#include <string>
#include <vector>

namespace streamguard {

struct Rule {
  std::string id;
  std::string pattern;
  std::string label;
  std::string severity;
};

[[nodiscard]] std::vector<Rule> load_rules_from_string(const std::string &json);
[[nodiscard]] std::vector<Rule> load_rules_from_file(const std::string &path);

}  // namespace streamguard

