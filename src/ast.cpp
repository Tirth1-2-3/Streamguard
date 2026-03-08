#include "streamguard/ast.hpp"

#include <iomanip>
#include <sstream>

namespace streamguard {

namespace {

[[nodiscard]] std::string escape_byte(unsigned char byte) {
  switch (byte) {
    case '\n':
      return "\\n";
    case '\r':
      return "\\r";
    case '\t':
      return "\\t";
    case '\\':
      return "\\\\";
    case '[':
      return "\\[";
    case ']':
      return "\\]";
    case '-':
      return "\\-";
    default:
      break;
  }

  if (byte >= 32 && byte <= 126) {
    return std::string(1, static_cast<char>(byte));
  }

  std::ostringstream out;
  out << "\\x" << std::uppercase << std::hex << std::setw(2) << std::setfill('0')
      << static_cast<int>(byte);
  return out.str();
}

}  // namespace

void CharSet::add(unsigned char byte) { bits.set(byte); }

void CharSet::add_range(unsigned char first, unsigned char last) {
  for (unsigned int value = first; value <= last; ++value) {
    bits.set(value);
  }
}

bool CharSet::contains(unsigned char byte) const { return bits.test(byte); }

std::string CharSet::describe() const {
  std::ostringstream out;
  out << '[';
  bool first = true;
  int i = 0;
  while (i < 256) {
    if (!bits.test(static_cast<std::size_t>(i))) {
      ++i;
      continue;
    }

    int j = i;
    while (j + 1 < 256 && bits.test(static_cast<std::size_t>(j + 1))) {
      ++j;
    }

    if (!first) {
      out << ' ';
    }
    first = false;

    if (j - i >= 2) {
      out << escape_byte(static_cast<unsigned char>(i)) << '-'
          << escape_byte(static_cast<unsigned char>(j));
    } else {
      for (int k = i; k <= j; ++k) {
        if (k != i) {
          out << ' ';
        }
        out << escape_byte(static_cast<unsigned char>(k));
      }
    }

    i = j + 1;
  }
  out << ']';
  return out.str();
}

CharSet CharSet::literal(unsigned char byte) {
  CharSet set;
  set.add(byte);
  return set;
}

CharSet CharSet::digits() {
  CharSet set;
  set.add_range('0', '9');
  return set;
}

CharSet CharSet::word() {
  CharSet set;
  set.add_range('a', 'z');
  set.add_range('A', 'Z');
  set.add_range('0', '9');
  set.add('_');
  return set;
}

CharSet CharSet::whitespace() {
  CharSet set;
  set.add(' ');
  set.add('\t');
  set.add('\n');
  set.add('\r');
  set.add('\f');
  set.add('\v');
  return set;
}

Node::Node(NodeKind kind) : kind(kind) {}

std::unique_ptr<Node> Node::empty() { return std::make_unique<Node>(NodeKind::Empty); }

std::unique_ptr<Node> Node::literal_node(char value) {
  auto node = std::make_unique<Node>(NodeKind::Literal);
  node->literal = value;
  return node;
}

std::unique_ptr<Node> Node::dot() { return std::make_unique<Node>(NodeKind::Dot); }

std::unique_ptr<Node> Node::class_node(const CharSet &set) {
  auto node = std::make_unique<Node>(NodeKind::Class);
  node->set = set;
  return node;
}

std::unique_ptr<Node> Node::anchor_start() {
  return std::make_unique<Node>(NodeKind::AnchorStart);
}

std::unique_ptr<Node> Node::anchor_end() {
  return std::make_unique<Node>(NodeKind::AnchorEnd);
}

std::unique_ptr<Node> Node::repeat_node(RepeatKind repeat, std::unique_ptr<Node> child) {
  auto node = std::make_unique<Node>(NodeKind::Repeat);
  node->repeat = repeat;
  node->children.push_back(std::move(child));
  return node;
}

std::unique_ptr<Node> Node::concat(std::vector<std::unique_ptr<Node>> parts) {
  if (parts.empty()) {
    return empty();
  }
  if (parts.size() == 1) {
    return std::move(parts.front());
  }
  auto node = std::make_unique<Node>(NodeKind::Concat);
  node->children = std::move(parts);
  return node;
}

std::unique_ptr<Node> Node::alternate(std::vector<std::unique_ptr<Node>> parts) {
  if (parts.empty()) {
    return empty();
  }
  if (parts.size() == 1) {
    return std::move(parts.front());
  }
  auto node = std::make_unique<Node>(NodeKind::Alternate);
  node->children = std::move(parts);
  return node;
}

}  // namespace streamguard

