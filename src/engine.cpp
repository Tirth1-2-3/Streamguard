#include "streamguard/engine.hpp"

#include <stack>
#include <string>
#include <unordered_map>
#include <unordered_set>

#include "streamguard/errors.hpp"
#include "streamguard/parser.hpp"

namespace streamguard
{

  namespace
  {

    class Builder
    {
    public:
      Builder(Nfa &nfa, int owner_rule) : nfa_(nfa), owner_rule_(owner_rule) {}

      [[nodiscard]] Fragment build(const Node &node)
      {
        switch (node.kind)
        {
        case NodeKind::Empty:
          return empty();
        case NodeKind::Literal:
          return one(EdgeKind::Class, CharSet::literal(static_cast<unsigned char>(node.literal)));
        case NodeKind::Dot:
          return one(EdgeKind::Dot, {});
        case NodeKind::Class:
          return one(EdgeKind::Class, node.set);
        case NodeKind::Concat:
          return concat(node.children);
        case NodeKind::Alternate:
          return alternate(node.children);
        case NodeKind::Repeat:
          return repeat(node.repeat, *node.children.front());
        case NodeKind::AnchorStart:
          return one(EdgeKind::AnchorStart, {});
        case NodeKind::AnchorEnd:
          return one(EdgeKind::AnchorEnd, {});
        }
        throw Error("unsupported AST node");
      }

    private:
      [[nodiscard]] Fragment empty()
      {
        const int start = nfa_.add_state(owner_rule_);
        const int accept = nfa_.add_state(owner_rule_);
        nfa_.add_edge(start, Edge{EdgeKind::Epsilon, accept, {}});
        return {start, accept};
      }

      [[nodiscard]] Fragment one(EdgeKind kind, const CharSet &set)
      {
        const int start = nfa_.add_state(owner_rule_);
        const int accept = nfa_.add_state(owner_rule_);
        nfa_.add_edge(start, Edge{kind, accept, set});
        return {start, accept};
      }

      [[nodiscard]] Fragment concat(const std::vector<std::unique_ptr<Node>> &parts)
      {
        Fragment current = build(*parts.front());
        for (std::size_t i = 1; i < parts.size(); ++i)
        {
          Fragment next = build(*parts[i]);
          nfa_.add_edge(current.accept, Edge{EdgeKind::Epsilon, next.start, {}});
          current.accept = next.accept;
        }
        return current;
      }

      [[nodiscard]] Fragment alternate(const std::vector<std::unique_ptr<Node>> &parts)
      {
        const int start = nfa_.add_state(owner_rule_);
        const int accept = nfa_.add_state(owner_rule_);

        // Thompson alternation: fan out with epsilon, then join back into one accept state.
        for (const auto &part : parts)
        {
          Fragment branch = build(*part);
          nfa_.add_edge(start, Edge{EdgeKind::Epsilon, branch.start, {}});
          nfa_.add_edge(branch.accept, Edge{EdgeKind::Epsilon, accept, {}});
        }
        return {start, accept};
      }

      [[nodiscard]] Fragment repeat(RepeatKind kind, const Node &child)
      {
        Fragment inner = build(child);
        const int start = nfa_.add_state(owner_rule_);
        const int accept = nfa_.add_state(owner_rule_);

        // Thompson repetition is just structured epsilon wiring around one inner fragment.
        switch (kind)
        {
        case RepeatKind::Star:
          nfa_.add_edge(start, Edge{EdgeKind::Epsilon, inner.start, {}});
          nfa_.add_edge(start, Edge{EdgeKind::Epsilon, accept, {}});
          nfa_.add_edge(inner.accept, Edge{EdgeKind::Epsilon, inner.start, {}});
          nfa_.add_edge(inner.accept, Edge{EdgeKind::Epsilon, accept, {}});
          break;
        case RepeatKind::Plus:
          nfa_.add_edge(start, Edge{EdgeKind::Epsilon, inner.start, {}});
          nfa_.add_edge(inner.accept, Edge{EdgeKind::Epsilon, inner.start, {}});
          nfa_.add_edge(inner.accept, Edge{EdgeKind::Epsilon, accept, {}});
          break;
        case RepeatKind::Optional:
          nfa_.add_edge(start, Edge{EdgeKind::Epsilon, inner.start, {}});
          nfa_.add_edge(start, Edge{EdgeKind::Epsilon, accept, {}});
          nfa_.add_edge(inner.accept, Edge{EdgeKind::Epsilon, accept, {}});
          break;
        }
        return {start, accept};
      }

      Nfa &nfa_;
      int owner_rule_ = -1;
    };

  } // namespace

  Program build_program(const std::vector<Rule> &rules)
  {
    if (rules.empty())
    {
      throw RulesError("rules file does not contain any rules");
    }

    Program program;
    program.rules = rules;
    program.nfa.start = program.nfa.add_state(-1);

    for (std::size_t rule_index = 0; rule_index < rules.size(); ++rule_index)
    {
      Builder builder(program.nfa, static_cast<int>(rule_index));
      NodePtr ast = parse_pattern(rules[rule_index].pattern);
      Fragment fragment = builder.build(*ast);
      program.nfa.add_edge(program.nfa.start, Edge{EdgeKind::Epsilon, fragment.start, {}});
      program.nfa.states[static_cast<std::size_t>(fragment.accept)].accept_rule =
          static_cast<int>(rule_index);
    }

    return program;
  }

  StreamScanner::StreamScanner(const Program &program) : program_(program) { reset(); }

  void StreamScanner::reset()
  {
    active_.clear();
    pending_list_.clear();
    offset_ = 0;
    line_ = 1;
    column_ = 1;
    line_start_ = true;
  }

  std::vector<StreamScanner::ActiveState> StreamScanner::unique_active(
      const std::vector<ActiveState> &states) const
  {
    std::vector<ActiveState> out;
    std::unordered_set<ActiveKey, ActiveKeyHash> seen;
    for (const ActiveState &state : states)
    {
      if (seen.insert(ActiveKey{state.state, state.start_offset}).second)
      {
        out.push_back(state);
      }
    }
    return out;
  }

  std::vector<StreamScanner::ActiveState> StreamScanner::closure(
      const std::vector<ActiveState> &seed,
      const PositionFlags &flags) const
  {
    std::vector<ActiveState> out;
    std::unordered_set<ActiveKey, ActiveKeyHash> seen;
    std::stack<ActiveState> stack;

    for (const ActiveState &state : seed)
    {
      stack.push(state);
    }

    while (!stack.empty())
    {
      ActiveState state = stack.top();
      stack.pop();

      if (!seen.insert(ActiveKey{state.state, state.start_offset}).second)
      {
        continue;
      }
      out.push_back(state);

      const State &nfa_state = program_.nfa.states[static_cast<std::size_t>(state.state)];
      for (const Edge &edge : nfa_state.edges)
      {
        bool follow = false;
        switch (edge.kind)
        {
        case EdgeKind::Epsilon:
          follow = true;
          break;
        case EdgeKind::AnchorStart:
          follow = flags.input_start || flags.line_start;
          break;
        case EdgeKind::AnchorEnd:
          follow = flags.input_end || flags.line_end;
          break;
        case EdgeKind::Class:
        case EdgeKind::Dot:
          break;
        }

        if (follow)
        {
          stack.push(ActiveState{edge.to, state.start_offset, state.start_line, state.start_column});
        }
      }
    }

    return out;
  }

  void StreamScanner::remember_accepts(const std::vector<ActiveState> &states)
  {
    std::unordered_map<PendingKey, std::size_t, PendingKeyHash> index_by_key;
    for (std::size_t i = 0; i < pending_list_.size(); ++i)
    {
      index_by_key.emplace(
          PendingKey{pending_list_[i].rule, pending_list_[i].start_offset},
          i);
    }

    for (const ActiveState &state : states)
    {
      const State &nfa_state = program_.nfa.states[static_cast<std::size_t>(state.state)];
      if (nfa_state.accept_rule < 0 || state.start_offset == offset_)
      {
        continue;
      }

      const PendingKey key{
          static_cast<std::size_t>(nfa_state.accept_rule),
          state.start_offset,
      };

      auto it = index_by_key.find(key);
      if (it == index_by_key.end())
      {
        pending_list_.push_back(PendingMatch{
            key.rule,
            state.start_offset,
            offset_,
            state.start_line,
            state.start_column,
        });
        index_by_key.emplace(key, pending_list_.size() - 1);
      }
      else
      {
        pending_list_[it->second].end_offset = offset_;
      }
    }
  }

  void StreamScanner::flush_finished(
      const std::vector<ActiveState> &continuing,
      const MatchSink &sink)
  {
    std::unordered_set<PendingKey, PendingKeyHash> still_alive;
    for (const ActiveState &state : continuing)
    {
      const State &nfa_state = program_.nfa.states[static_cast<std::size_t>(state.state)];
      if (nfa_state.owner_rule < 0)
      {
        continue;
      }
      still_alive.insert(PendingKey{
          static_cast<std::size_t>(nfa_state.owner_rule),
          state.start_offset,
      });
    }

    std::vector<PendingMatch> keep;
    keep.reserve(pending_list_.size());
    for (const PendingMatch &pending : pending_list_)
    {
      if (still_alive.count(PendingKey{pending.rule, pending.start_offset}))
      {
        keep.push_back(pending);
        continue;
      }

      const Rule &rule = program_.rules[pending.rule];
      sink(Match{
          rule.id,
          rule.label,
          rule.severity,
          pending.start_offset,
          pending.end_offset,
          pending.start_line,
          pending.start_column,
      });
    }
    pending_list_ = std::move(keep);
  }

  void StreamScanner::step(char byte, bool has_byte, const MatchSink &sink)
  {
    std::vector<ActiveState> seed = active_;
    if (has_byte)
    {
      seed.push_back(ActiveState{program_.nfa.start, offset_, line_, column_});
    }

    const PositionFlags flags{
        offset_ == 0,
        line_start_,
        !has_byte || byte == '\n',
        !has_byte,
    };

    // We always expand epsilon and anchor transitions before trying to consume a byte.
    const std::vector<ActiveState> expanded = closure(seed, flags);
    remember_accepts(expanded);

    if (!has_byte)
    {
      flush_finished({}, sink);
      return;
    }

    std::vector<ActiveState> next;
    for (const ActiveState &state : expanded)
    {
      const State &nfa_state = program_.nfa.states[static_cast<std::size_t>(state.state)];
      for (const Edge &edge : nfa_state.edges)
      {
        if (edge.kind == EdgeKind::Class &&
            edge.set.contains(static_cast<unsigned char>(byte)))
        {
          next.push_back(ActiveState{edge.to, state.start_offset, state.start_line, state.start_column});
        }
        else if (edge.kind == EdgeKind::Dot && byte != '\n')
        {
          next.push_back(ActiveState{edge.to, state.start_offset, state.start_line, state.start_column});
        }
      }
    }

    active_ = unique_active(next);

    // A pending match is emitted only when that rule/start pair has no live path left.
    flush_finished(active_, sink);

    ++offset_;
    if (byte == '\n')
    {
      ++line_;
      column_ = 1;
      line_start_ = true;
    }
    else
    {
      ++column_;
      line_start_ = false;
    }
  }

  void StreamScanner::push(std::string_view chunk, const MatchSink &sink)
  {
    for (char byte : chunk)
    {
      step(byte, true, sink);
    }
  }

  void StreamScanner::finish(const MatchSink &sink)
  {
    step('\0', false, sink);
  }

  ScanStats scan_stream(
      std::istream &input,
      StreamScanner &scanner,
      std::size_t chunk_size,
      const MatchSink &sink)
  {
    std::string buffer(chunk_size, '\0');
    ScanStats stats;

    while (input.good())
    {
      input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
      const std::streamsize count = input.gcount();
      if (count <= 0)
      {
        break;
      }

      scanner.push(
          std::string_view(buffer.data(), static_cast<std::size_t>(count)),
          [&](const Match &match)
          {
            ++stats.matches;
            sink(match);
          });
    }

    scanner.finish([&](const Match &match)
                   {
    ++stats.matches;
    sink(match); });
    stats.bytes = scanner.bytes_seen();
    return stats;
  }

} // namespace streamguard
