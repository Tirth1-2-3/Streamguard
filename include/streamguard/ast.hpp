#pragma once

#include <bitset>
#include <memory>
#include <string>
#include <vector>

namespace streamguard {

struct CharSet {
  std::bitset<256> bits;

  void add(unsigned char byte);
  void add_range(unsigned char first, unsigned char last);
  [[nodiscard]] bool contains(unsigned char byte) const;
  [[nodiscard]] std::string describe() const;

  [[nodiscard]] static CharSet literal(unsigned char byte);
  [[nodiscard]] static CharSet digits();
  [[nodiscard]] static CharSet word();
  [[nodiscard]] static CharSet whitespace();
};

enum class NodeKind {
  Empty,
  Literal,
  Dot,
  Class,
  Concat,
  Alternate,
  Repeat,
  AnchorStart,
  AnchorEnd,
};

enum class RepeatKind {
  Star,
  Plus,
  Optional,
};

struct Node {
  explicit Node(NodeKind kind);

  NodeKind kind;
  char literal = '\0';
  CharSet set;
  RepeatKind repeat = RepeatKind::Star;
  std::vector<std::unique_ptr<Node>> children;

  static std::unique_ptr<Node> empty();
  static std::unique_ptr<Node> literal_node(char value);
  static std::unique_ptr<Node> dot();
  static std::unique_ptr<Node> class_node(const CharSet &set);
  static std::unique_ptr<Node> anchor_start();
  static std::unique_ptr<Node> anchor_end();
  static std::unique_ptr<Node> repeat_node(RepeatKind repeat, std::unique_ptr<Node> child);
  static std::unique_ptr<Node> concat(std::vector<std::unique_ptr<Node>> parts);
  static std::unique_ptr<Node> alternate(std::vector<std::unique_ptr<Node>> parts);
};

using NodePtr = std::unique_ptr<Node>;

}  // namespace streamguard

