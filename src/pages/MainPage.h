#pragma once
#include "../Page.h"

// Left: animated character. Right: details of one session.
class MainPage : public Page {
 public:
  void enter() override;
  void draw(const AgentState& state, uint32_t now) override;
  void tap(int x, int y, const AgentState& state) override;
  void screenshot(Print& out) override;

 private:
  static constexpr int kLeftW = 120, kRightW = 200, kH = 240;
  const Session* pick(const AgentState& state) const;
  void drawLeft(const AgentState& state, const Session* s, uint32_t now);
  void drawRight(const AgentState& state, const Session* s, uint32_t now);
  void bar(int y, const char* label, int pct, const char* note);

  M5Canvas left_{&M5.Display}, right_{&M5.Display};
  bool ready_ = false;
  char pinned_[12] = "";       // session chosen by tapping
  uint32_t pinnedAt_ = 0;
  uint32_t lastRight_ = 0, lastRevision_ = UINT32_MAX;
};
