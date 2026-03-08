#pragma once

#include <cstddef>
#include <functional>
#include <istream>
#include <string>
#include <string_view>
#include <vector>

#include "streamguard/nfa.hpp"
#include "streamguard/rules.hpp"

namespace streamguard {

struct Program {
  Nfa nfa;
  std::vector<Rule> rules;
};

struct Match {
  std::string rule_id;
  std::string label;
  std::string severity;
  std::size_t start_offset = 0;
  std::size_t end_offset = 0;
  std::size_t line = 1;
  std::size_t column = 1;
};

using MatchSink = std::function<void(const Match &)>;

struct ScanStats {
  std::size_t bytes = 0;
  std::size_t matches = 0;
};

[[nodiscard]] Program build_program(const std::vector<Rule> &rules);

class StreamScanner {
public:
  explicit StreamScanner(const Program &program);

  void reset();
  void push(std::string_view chunk, const MatchSink &sink);
  void finish(const MatchSink &sink);
  [[nodiscard]] std::size_t bytes_seen() const noexcept { return offset_; }

private:
  struct ActiveState {
    int state = -1;
    std::size_t start_offset = 0;
    std::size_t start_line = 1;
    std::size_t start_column = 1;
  };

  struct ActiveKey {
    int state = -1;
    std::size_t start_offset = 0;

    bool operator==(const ActiveKey &other) const {
      return state == other.state && start_offset == other.start_offset;
    }
  };

  struct ActiveKeyHash {
    std::size_t operator()(const ActiveKey &key) const noexcept {
      return std::hash<int>{}(key.state) ^
             (std::hash<std::size_t>{}(key.start_offset) << 1U);
    }
  };

  struct PendingKey {
    std::size_t rule = 0;
    std::size_t start_offset = 0;

    bool operator==(const PendingKey &other) const {
      return rule == other.rule && start_offset == other.start_offset;
    }
  };

  struct PendingKeyHash {
    std::size_t operator()(const PendingKey &key) const noexcept {
      return std::hash<std::size_t>{}(key.rule) ^
             (std::hash<std::size_t>{}(key.start_offset) << 1U);
    }
  };

  struct PendingMatch {
    std::size_t rule = 0;
    std::size_t start_offset = 0;
    std::size_t end_offset = 0;
    std::size_t start_line = 1;
    std::size_t start_column = 1;
  };

  struct PositionFlags {
    bool input_start = false;
    bool line_start = false;
    bool line_end = false;
    bool input_end = false;
  };

  [[nodiscard]] std::vector<ActiveState> closure(
      const std::vector<ActiveState> &seed,
      const PositionFlags &flags) const;
  [[nodiscard]] std::vector<ActiveState> unique_active(
      const std::vector<ActiveState> &states) const;
  void remember_accepts(const std::vector<ActiveState> &states);
  void flush_finished(const std::vector<ActiveState> &continuing, const MatchSink &sink);
  void step(char byte, bool has_byte, const MatchSink &sink);

  const Program &program_;
  std::vector<ActiveState> active_;
  std::size_t offset_ = 0;
  std::size_t line_ = 1;
  std::size_t column_ = 1;
  bool line_start_ = true;
  std::vector<PendingMatch> pending_list_;
};

[[nodiscard]] ScanStats scan_stream(
    std::istream &input,
    StreamScanner &scanner,
    std::size_t chunk_size,
    const MatchSink &sink);

}  // namespace streamguard
