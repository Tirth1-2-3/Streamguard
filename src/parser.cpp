#include "streamguard/parser.hpp"

#include <utility>

#include "streamguard/errors.hpp"
#include "streamguard/lexer.hpp"

namespace streamguard {

namespace {

class Parser {
public:
  explicit Parser(std::vector<Token> tokens) : tokens_(std::move(tokens)) {}

  [[nodiscard]] NodePtr parse() {
    if (peek().kind == TokenKind::End) {
      throw RegexError(0, "empty patterns are not supported");
    }

    NodePtr root = alternation();
    if (peek().kind != TokenKind::End) {
      throw RegexError(peek().position, "unexpected trailing token");
    }
    return root;
  }

private:
  [[nodiscard]] const Token &peek() const { return tokens_[index_]; }

  [[nodiscard]] bool take(TokenKind kind) {
    if (peek().kind != kind) {
      return false;
    }
    ++index_;
    return true;
  }

  [[nodiscard]] NodePtr alternation() {
    std::vector<std::unique_ptr<Node>> parts;
    NodePtr left = concatenation();
    if (!left) {
      throw RegexError(peek().position, "expected expression");
    }
    parts.push_back(std::move(left));

    while (take(TokenKind::Pipe)) {
      NodePtr right = concatenation();
      if (!right) {
        throw RegexError(peek().position, "expected expression after '|'");
      }
      parts.push_back(std::move(right));
    }

    return Node::alternate(std::move(parts));
  }

  [[nodiscard]] NodePtr concatenation() {
    std::vector<std::unique_ptr<Node>> parts;
    while (peek().kind != TokenKind::End &&
           peek().kind != TokenKind::RightParen &&
           peek().kind != TokenKind::Pipe) {
      parts.push_back(postfix());
    }

    if (parts.empty()) {
      return nullptr;
    }
    return Node::concat(std::move(parts));
  }

  [[nodiscard]] NodePtr postfix() {
    NodePtr node = primary();
    bool already_quantified = false;

    while (true) {
      if (take(TokenKind::Star)) {
        if (already_quantified) {
          throw RegexError(tokens_[index_ - 1].position, "lazy or repeated quantifiers are not supported");
        }
        node = Node::repeat_node(RepeatKind::Star, std::move(node));
        already_quantified = true;
        continue;
      }
      if (take(TokenKind::Plus)) {
        if (already_quantified) {
          throw RegexError(tokens_[index_ - 1].position, "lazy or repeated quantifiers are not supported");
        }
        node = Node::repeat_node(RepeatKind::Plus, std::move(node));
        already_quantified = true;
        continue;
      }
      if (take(TokenKind::Question)) {
        if (already_quantified) {
          throw RegexError(tokens_[index_ - 1].position, "lazy or repeated quantifiers are not supported");
        }
        node = Node::repeat_node(RepeatKind::Optional, std::move(node));
        already_quantified = true;
        continue;
      }
      break;
    }

    return node;
  }

  [[nodiscard]] NodePtr primary() {
    const Token token = peek();
    ++index_;

    switch (token.kind) {
      case TokenKind::Literal:
        return Node::literal_node(token.literal);
      case TokenKind::Dot:
        return Node::dot();
      case TokenKind::Class:
        return Node::class_node(token.set);
      case TokenKind::AnchorStart:
        return Node::anchor_start();
      case TokenKind::AnchorEnd:
        return Node::anchor_end();
      case TokenKind::LeftParen: {
        NodePtr inside = alternation();
        if (!take(TokenKind::RightParen)) {
          throw RegexError(peek().position, "unterminated group");
        }
        return inside;
      }
      case TokenKind::RightParen:
        throw RegexError(token.position, "unexpected ')'");
      case TokenKind::Pipe:
        throw RegexError(token.position, "unexpected '|'");
      case TokenKind::Star:
      case TokenKind::Plus:
      case TokenKind::Question:
        throw RegexError(token.position, "quantifier has nothing to repeat");
      case TokenKind::End:
        throw RegexError(token.position, "unexpected end of pattern");
    }
    throw RegexError(token.position, "unknown token");
  }

  std::vector<Token> tokens_;
  std::size_t index_ = 0;
};

}  // namespace

NodePtr parse_pattern(const std::string &pattern) {
  Lexer lexer(pattern);
  Parser parser(lexer.run());
  return parser.parse();
}

}  // namespace streamguard

