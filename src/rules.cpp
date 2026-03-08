#include "streamguard/rules.hpp"

#include <cctype>
#include <fstream>
#include <sstream>
#include <string>
#include <unordered_map>
#include <utility>
#include <variant>

#include "streamguard/errors.hpp"

namespace streamguard {

namespace {

struct JsonValue {
  using Object = std::unordered_map<std::string, JsonValue>;
  using Array = std::vector<JsonValue>;
  std::variant<std::string, Object, Array> value;

  [[nodiscard]] bool is_string() const { return std::holds_alternative<std::string>(value); }
  [[nodiscard]] bool is_object() const { return std::holds_alternative<Object>(value); }
  [[nodiscard]] bool is_array() const { return std::holds_alternative<Array>(value); }

  [[nodiscard]] const std::string &as_string() const { return std::get<std::string>(value); }
  [[nodiscard]] const Object &as_object() const { return std::get<Object>(value); }
  [[nodiscard]] const Array &as_array() const { return std::get<Array>(value); }
};

class JsonReader {
public:
  explicit JsonReader(const std::string &text) : text_(text) {}

  [[nodiscard]] JsonValue read() {
    JsonValue value = value_node();
    skip_ws();
    if (pos_ != text_.size()) {
      throw RulesError("unexpected trailing JSON content");
    }
    return value;
  }

private:
  void skip_ws() {
    while (pos_ < text_.size() && std::isspace(static_cast<unsigned char>(text_[pos_]))) {
      ++pos_;
    }
  }

  [[nodiscard]] char peek() const {
    if (pos_ >= text_.size()) {
      throw RulesError("unexpected end of JSON input");
    }
    return text_[pos_];
  }

  [[nodiscard]] char take() {
    const char ch = peek();
    ++pos_;
    return ch;
  }

  [[nodiscard]] JsonValue value_node() {
    skip_ws();
    switch (peek()) {
      case '"':
        return JsonValue{string_node()};
      case '{':
        return JsonValue{object_node()};
      case '[':
        return JsonValue{array_node()};
      default:
        throw RulesError("rules JSON only supports arrays, objects, and strings");
    }
  }

  [[nodiscard]] std::string string_node() {
    (void)take();
    std::string out;
    while (pos_ < text_.size()) {
      const char ch = take();
      if (ch == '"') {
        return out;
      }
      if (ch != '\\') {
        out.push_back(ch);
        continue;
      }

      const char esc = take();
      switch (esc) {
        case '"':
        case '\\':
        case '/':
          out.push_back(esc);
          break;
        case 'b':
          out.push_back('\b');
          break;
        case 'f':
          out.push_back('\f');
          break;
        case 'n':
          out.push_back('\n');
          break;
        case 'r':
          out.push_back('\r');
          break;
        case 't':
          out.push_back('\t');
          break;
        case 'u':
          throw RulesError("unicode escapes are not supported in rules JSON");
        default:
          throw RulesError("unsupported escape in JSON string");
      }
    }
    throw RulesError("unterminated JSON string");
  }

  [[nodiscard]] JsonValue::Object object_node() {
    JsonValue::Object out;
    (void)take();
    skip_ws();
    if (peek() == '}') {
      (void)take();
      return out;
    }

    while (true) {
      skip_ws();
      if (peek() != '"') {
        throw RulesError("JSON object keys must be strings");
      }
      const std::string key = string_node();
      skip_ws();
      if (take() != ':') {
        throw RulesError("expected ':' after object key");
      }
      out.emplace(key, value_node());
      skip_ws();
      const char ch = take();
      if (ch == '}') {
        break;
      }
      if (ch != ',') {
        throw RulesError("expected ',' or '}' in object");
      }
    }
    return out;
  }

  [[nodiscard]] JsonValue::Array array_node() {
    JsonValue::Array out;
    (void)take();
    skip_ws();
    if (peek() == ']') {
      (void)take();
      return out;
    }

    while (true) {
      out.push_back(value_node());
      skip_ws();
      const char ch = take();
      if (ch == ']') {
        break;
      }
      if (ch != ',') {
        throw RulesError("expected ',' or ']' in array");
      }
    }
    return out;
  }

  const std::string &text_;
  std::size_t pos_ = 0;
};

[[nodiscard]] const std::string &must_string(
    const JsonValue::Object &object,
    const std::string &name) {
  const auto it = object.find(name);
  if (it == object.end()) {
    throw RulesError("missing required field '" + name + "'");
  }
  if (!it->second.is_string()) {
    throw RulesError("field '" + name + "' must be a string");
  }
  return it->second.as_string();
}

}  // namespace

std::vector<Rule> load_rules_from_string(const std::string &json) {
  JsonReader reader(json);
  JsonValue root = reader.read();
  if (!root.is_array()) {
    throw RulesError("rules file must contain a top-level array");
  }

  std::vector<Rule> rules;
  for (const JsonValue &item : root.as_array()) {
    if (!item.is_object()) {
      throw RulesError("each rule must be a JSON object");
    }
    const auto &object = item.as_object();
    rules.push_back(Rule{
        must_string(object, "id"),
        must_string(object, "pattern"),
        must_string(object, "label"),
        must_string(object, "severity"),
    });
  }

  if (rules.empty()) {
    throw RulesError("rules file does not contain any rules");
  }
  return rules;
}

std::vector<Rule> load_rules_from_file(const std::string &path) {
  std::ifstream in(path);
  if (!in) {
    throw RulesError("unable to open rules file: " + path);
  }
  std::ostringstream buffer;
  buffer << in.rdbuf();
  return load_rules_from_string(buffer.str());
}

}  // namespace streamguard

