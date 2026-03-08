#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "streamguard/ast.hpp"

namespace streamguard {

enum class TokenKind {
  End,
  Literal,
  Dot,
  LeftParen,
  RightParen,
  Pipe,
  Star,
  Plus,
  Question,
  AnchorStart,
  AnchorEnd,
  Class,
};

struct Token {
  TokenKind kind = TokenKind::End;
  std::size_t position = 0;
  char literal = '\0';
  CharSet set;
};

class Lexer {
public:
  explicit Lexer(std::string pattern);
  [[nodiscard]] std::vector<Token> run() const;

private:
  std::string pattern_;
};

}  // namespace streamguard

