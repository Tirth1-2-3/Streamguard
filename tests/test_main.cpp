#include <functional>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#include "streamguard/engine.hpp"
#include "streamguard/errors.hpp"
#include "streamguard/lexer.hpp"
#include "streamguard/parser.hpp"
#include "streamguard/rules.hpp"

namespace streamguard {
namespace {

struct Failure : std::runtime_error {
  using std::runtime_error::runtime_error;
};

struct Case {
  std::string name;
  std::function<void()> fn;
};

void expect(bool condition, const std::string &message) {
  if (!condition) {
    throw Failure(message);
  }
}

template <typename T, typename U>
void expect_eq(const T &left, const U &right, const std::string &message) {
  if (!(left == right)) {
    std::ostringstream out;
    out << message << " expected=" << right << " actual=" << left;
    throw Failure(out.str());
  }
}

template <typename E, typename F>
void expect_throw(F fn, const std::string &message) {
  try {
    fn();
  } catch (const E &) {
    return;
  } catch (const std::exception &error) {
    throw Failure(message + " wrong exception: " + error.what());
  }
  throw Failure(message + " did not throw");
}

[[nodiscard]] std::vector<Match> run_scan(
    const std::vector<Rule> &rules,
    const std::string &input,
    std::size_t chunk = 4096) {
  Program program = build_program(rules);
  StreamScanner scanner(program);
  std::istringstream source(input);
  std::vector<Match> matches;
  const ScanStats stats = scan_stream(source, scanner, chunk, [&](const Match &match) {
    matches.push_back(match);
  });
  (void)stats;
  return matches;
}

void test_lexer() {
  Lexer lexer(R"(ab\.\d+[a-z]?)");
  const auto tokens = lexer.run();
  expect_eq(tokens.size(), static_cast<std::size_t>(8), "wrong token count");
  expect(tokens[0].kind == TokenKind::Literal, "expected literal");
  expect(tokens[2].kind == TokenKind::Literal, "expected escaped literal");
  expect(tokens[3].kind == TokenKind::Class, "expected class token");
  expect(tokens[6].kind == TokenKind::Question, "expected question");
  expect(tokens[7].kind == TokenKind::End, "expected end token");
}

void test_parser_precedence() {
  NodePtr ast = parse_pattern("ab|cd*");
  expect(ast->kind == NodeKind::Alternate, "root should be alternation");
  expect(ast->children[0]->kind == NodeKind::Concat, "left branch should be concat");
  expect(ast->children[1]->children[1]->kind == NodeKind::Repeat, "repeat should bind tighter");
}

void test_literal() {
  const auto matches = run_scan({Rule{"R1", "ERROR", "error", "high"}}, "abc ERROR xyz");
  expect_eq(matches.size(), static_cast<std::size_t>(1), "literal should match once");
  expect_eq(matches[0].start_offset, static_cast<std::size_t>(4), "wrong match offset");
}

void test_alternation() {
  const auto matches = run_scan({Rule{"R1", "WARN|ERROR", "sev", "medium"}}, "WARN ERROR");
  expect_eq(matches.size(), static_cast<std::size_t>(2), "alternation should match twice");
}

void test_quantifiers() {
  const auto matches = run_scan(
      {
          {"S", "ab*", "star", "low"},
          {"P", "ab+", "plus", "low"},
          {"O", "colou?r", "optional", "low"},
      },
      "abbb color colour");

  bool star = false;
  bool plus = false;
  bool optional = false;
  for (const Match &match : matches) {
    star = star || match.rule_id == "S";
    plus = plus || match.rule_id == "P";
    optional = optional || match.rule_id == "O";
  }
  expect(star, "missing star match");
  expect(plus, "missing plus match");
  expect(optional, "missing optional match");
}

void test_classes() {
  const auto matches = run_scan({Rule{"R1", "user\\d+", "user", "low"}}, "hello user42");
  expect_eq(matches.size(), static_cast<std::size_t>(1), "class should match once");
  expect_eq(matches[0].start_offset, static_cast<std::size_t>(6), "wrong class offset");
}

void test_anchors() {
  const auto matches = run_scan({Rule{"R1", "^ERROR$", "err", "high"}}, "INFO\nERROR\nWARN", 2);
  expect_eq(matches.size(), static_cast<std::size_t>(1), "anchor should match once");
  expect_eq(matches[0].line, static_cast<std::size_t>(2), "anchor should report line 2");
}

void test_multiple_patterns() {
  const auto matches = run_scan(
      {
          {"R1", "ERROR", "error", "high"},
          {"R2", "timeout", "timeout", "medium"},
          {"R3", "ERROR.*timeout", "combo", "high"},
      },
      "[ERROR] request timeout");

  bool r1 = false;
  bool r2 = false;
  bool r3 = false;
  for (const Match &match : matches) {
    r1 = r1 || match.rule_id == "R1";
    r2 = r2 || match.rule_id == "R2";
    r3 = r3 || match.rule_id == "R3";
  }
  expect(r1 && r2 && r3, "missing multi-pattern matches");
}

void test_streaming_boundary() {
  const auto matches = run_scan(
      {Rule{"R1", "authentication failed", "auth", "high"}},
      "authentication failed",
      3);
  expect_eq(matches.size(), static_cast<std::size_t>(1), "streaming should survive chunk boundary");
}

void test_bad_regex() {
  expect_throw<RegexError>([] { (void)parse_pattern("a*?"); }, "lazy quantifier should fail");
  expect_throw<RegexError>([] { (void)parse_pattern("[^a]"); }, "negated class should fail");
}

void test_bad_rules() {
  expect_throw<RulesError>(
      [] { (void)load_rules_from_string(R"({"id":"R1"})"); },
      "top level object should fail");
  expect_throw<RulesError>(
      [] { (void)load_rules_from_string(R"([{"id":"R1","pattern":"a","label":"x"}])"); },
      "missing severity should fail");
}

}  // namespace
}  // namespace streamguard

int main() {
  using namespace streamguard;

  const std::vector<Case> cases = {
      {"lexer", test_lexer},
      {"parser precedence", test_parser_precedence},
      {"literal", test_literal},
      {"alternation", test_alternation},
      {"quantifiers", test_quantifiers},
      {"classes", test_classes},
      {"anchors", test_anchors},
      {"multiple patterns", test_multiple_patterns},
      {"streaming boundary", test_streaming_boundary},
      {"bad regex", test_bad_regex},
      {"bad rules", test_bad_rules},
  };

  for (const Case &test : cases) {
    try {
      test.fn();
    } catch (const std::exception &error) {
      std::cerr << "[FAIL] " << test.name << ": " << error.what() << '\n';
      return 1;
    }
  }

  std::cout << "passed " << cases.size() << " tests\n";
  return 0;
}

