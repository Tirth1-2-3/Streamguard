#pragma once

#include <vector>

#include "streamguard/ast.hpp"

namespace streamguard {

enum class EdgeKind {
  Epsilon,
  Class,
  Dot,
  AnchorStart,
  AnchorEnd,
};

struct Edge {
  EdgeKind kind = EdgeKind::Epsilon;
  int to = -1;
  CharSet set;
};

struct State {
  int owner_rule = -1;
  int accept_rule = -1;
  std::vector<Edge> edges;
};

struct Fragment {
  int start = -1;
  int accept = -1;
};

class Nfa {
public:
  int add_state(int owner_rule = -1);
  void add_edge(int from, Edge edge);

  int start = -1;
  std::vector<State> states;
};

}  // namespace streamguard
