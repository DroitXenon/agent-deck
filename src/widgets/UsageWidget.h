#pragma once
#include "../Widget.h"

// Claude usage in detail. Tap: next page (limits, today, last 7 days).
class UsageWidget : public Widget {
 public:
  const char* name() const override { return "Usage"; }
  void draw(M5Canvas& g, const AgentState& state, uint32_t now) override;
  void tap(int x, int y, const AgentState& state) override;

 private:
  static constexpr int kPages = 3;
  void drawLimit(M5Canvas& g, int y, const char* label, const Limit& l, int32_t window, int32_t age);
  void drawPeriod(M5Canvas& g, const Period& p, const Usage& u, bool week);
  int page_ = 0;
};
