#pragma once
#include "Page.h"

class PageManager {
 public:
  void add(Page* page);
  void begin();
  void loop(const AgentState& state);
  void screenshot(Print& out) { if (count_) pages_[current_]->screenshot(out); }

 private:
  static constexpr int kMaxPages = 8;
  static constexpr uint32_t kFrameMs = 50;
  Page* pages_[kMaxPages] = {};
  int count_ = 0, current_ = 0;
  uint32_t lastFrame_ = 0;
};
