#pragma once
#include "AgentState.h"

// Reads newline-delimited JSON snapshots from the Mac bridge over USB.
class Link {
 public:
  void begin();
  void loop(AgentState& state);

 private:
  static constexpr size_t kMaxLine = 4096;
  static constexpr uint32_t kTimeoutMs = 7000;  // the bridge repeats every 2 s
  void apply(AgentState& state);
  char line_[kMaxLine];
  size_t len_ = 0;
  bool overflow_ = false;
};
