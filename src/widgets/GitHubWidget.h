#pragma once
#include "../Widget.h"

// The user's GitHub account. Tap: next page (contribution graph, activity, profile).
class GitHubWidget : public Widget {
 public:
  const char* name() const override { return "GitHub"; }
  void draw(M5Canvas& g, const AgentState& state, uint32_t now) override;
  void tap(int x, int y, const AgentState& state) override;

 private:
  static constexpr int kPages = 3;
  void drawGraph(M5Canvas& g, const GitHub& h);
  void drawActivity(M5Canvas& g, const GitHub& h);
  void drawProfile(M5Canvas& g, const GitHub& h);
  int page_ = 0;
};
