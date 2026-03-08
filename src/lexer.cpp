#include "streamguard/lexer.hpp"

#include <utility>

#include "streamguard/errors.hpp"

namespace streamguard {

namespace {

struct ClassAtom {
  bool single = false;
  unsigned char byte = 0;
  CharSet set;
};

[[nodiscard]] ClassAtom one_byte(unsigned char byte) {
  ClassAtom atom;
  atom.single = true;
  atom.byte = byte;
  atom.set.add(byte);
  return atom;
}

}  // namespace

Lexer::Lexer(std::string pattern) : pattern_(std::move(pattern)) {}

std::vector<Token> Lexer::run() const {
  std::vector<Token> out;
  std::size_t i = 0;

  const auto escaped = [&](std::size_t slash, bool in_class) -> ClassAtom {
    if (i >= pattern_.size()) {
      throw RegexError(slash, "dangling escape");
    }

    const char ch = pattern_[i++];
    switch (ch) {
      case 'd':
        return ClassAtom{false, 0, CharSet::digits()};
      case 'w':
        return ClassAtom{false, 0, CharSet::word()};
      case 's':
        return ClassAtom{false, 0, CharSet::whitespace()};
      case 'n':
        return one_byte('\n');
      case 'r':
        return one_byte('\r');
      case 't':
        return one_byte('\t');
      case '\\':
      case '.':
      case '*':
      case '+':
      case '?':
      case '(':
      case ')':
      case '[':
      case ']':
      case '{':
      case '}':
      case '|':
      case '^':
      case '$':
      case '-':
        return one_byte(static_cast<unsigned char>(ch));
      default:
        if (ch >= '0' && ch <= '9') {
          throw RegexError(slash, "backreferences are not supported");
        }
        if (in_class) {
          throw RegexError(slash, std::string("unsupported class escape \\") + ch);
        }
        throw RegexError(slash, std::string("unsupported escape \\") + ch);
    }
  };

  const auto read_class = [&](std::size_t start) {
    if (i >= pattern_.size()) {
      throw RegexError(start, "unterminated character class");
    }
    if (pattern_[i] == '^') {
      throw RegexError(i, "negated character classes are not supported");
    }

    CharSet set;
    bool saw_any = false;

    const auto atom = [&](std::size_t pos) -> ClassAtom {
      if (i >= pattern_.size()) {
        throw RegexError(start, "unterminated character class");
      }
      char ch = pattern_[i++];
      if (ch == '\\') {
        return escaped(pos, true);
      }
      if (ch == ']') {
        throw RegexError(pos, "empty character class");
      }
      return one_byte(static_cast<unsigned char>(ch));
    };

    while (i < pattern_.size()) {
      if (pattern_[i] == ']') {
        ++i;
        if (!saw_any) {
          throw RegexError(start, "empty character class");
        }
        out.push_back(Token{TokenKind::Class, start, '\0', set});
        return;
      }

      const std::size_t first_pos = i;
      ClassAtom first = atom(first_pos);
      if (i < pattern_.size() && pattern_[i] == '-' &&
          i + 1 < pattern_.size() && pattern_[i + 1] != ']') {
        if (!first.single) {
          throw RegexError(first_pos, "range start must be a single character");
        }
        ++i;
        const std::size_t second_pos = i;
        ClassAtom second = atom(second_pos);
        if (!second.single) {
          throw RegexError(second_pos, "range end must be a single character");
        }
        if (first.byte > second.byte) {
          throw RegexError(first_pos, "character range is reversed");
        }
        set.add_range(first.byte, second.byte);
        saw_any = true;
        continue;
      }

      for (int byte = 0; byte < 256; ++byte) {
        if (first.set.contains(static_cast<unsigned char>(byte))) {
          set.add(static_cast<unsigned char>(byte));
          saw_any = true;
        }
      }
    }

    throw RegexError(start, "unterminated character class");
  };

  while (i < pattern_.size()) {
    const std::size_t pos = i;
    const char ch = pattern_[i++];
    switch (ch) {
      case '.':
        out.push_back(Token{TokenKind::Dot, pos, '\0', {}});
        break;
      case '(':
        out.push_back(Token{TokenKind::LeftParen, pos, '\0', {}});
        break;
      case ')':
        out.push_back(Token{TokenKind::RightParen, pos, '\0', {}});
        break;
      case '|':
        out.push_back(Token{TokenKind::Pipe, pos, '\0', {}});
        break;
      case '*':
        out.push_back(Token{TokenKind::Star, pos, '\0', {}});
        break;
      case '+':
        out.push_back(Token{TokenKind::Plus, pos, '\0', {}});
        break;
      case '?':
        out.push_back(Token{TokenKind::Question, pos, '\0', {}});
        break;
      case '^':
        out.push_back(Token{TokenKind::AnchorStart, pos, '\0', {}});
        break;
      case '$':
        out.push_back(Token{TokenKind::AnchorEnd, pos, '\0', {}});
        break;
      case '[':
        read_class(pos);
        break;
      case '\\': {
        ClassAtom atom = escaped(pos, false);
        if (atom.single) {
          out.push_back(Token{TokenKind::Literal, pos, static_cast<char>(atom.byte), {}});
        } else {
          out.push_back(Token{TokenKind::Class, pos, '\0', atom.set});
        }
        break;
      }
      case '{':
      case '}':
        throw RegexError(pos, "bounded repetition with braces is not supported");
      default:
        out.push_back(Token{TokenKind::Literal, pos, ch, {}});
        break;
    }
  }

  out.push_back(Token{TokenKind::End, pattern_.size(), '\0', {}});
  return out;
}

}  // namespace streamguard
