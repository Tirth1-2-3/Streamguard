#include "streamguard/nfa.hpp"

namespace streamguard {

int Nfa::add_state(int owner_rule) {
  states.push_back(State{owner_rule, -1, {}});
  return static_cast<int>(states.size() - 1);
}

void Nfa::add_edge(int from, Edge edge) {
  states.at(static_cast<std::size_t>(from)).edges.push_back(std::move(edge));
}

}  // namespace streamguard
