#pragma once
#include "../Widget.h"

// Left: animated character. Right: details of one Claude session.
// Tap: quiets an alert, otherwise the character says hello.
// Long press: menu to choose which task to show.
class SessionWidget : public Widget {
 public:
  const char* name() const override { return "Session"; }
  void draw(M5Canvas& g, const AgentState& state, uint32_t now) override;
  void tap(int x, int y, const AgentState& state) override;
  void longPress(int x, int y, const AgentState& state) override;
  bool modal() const override { return menu_; }
  void scroll(int dy) override;

 private:
  static constexpr int kMax = AgentState::kMaxSessions;
  using Id = char[sizeof(Session::id)];

  const Session* pick(const AgentState& state) const;
  bool quieted(const Session& s) const;
  void forgetOldAlerts(const AgentState& state);
  void drawLeft(M5Canvas& g, const AgentState& state, const Session* s, uint32_t now);
  void drawRight(M5Canvas& g, const AgentState& state, const Session* s, uint32_t now);
  void drawMenu(M5Canvas& g, const AgentState& state);
  void bar(M5Canvas& g, int y, const char* label, int pct, const char* note);

  Id chosen_ = "";        // empty means automatic
  Id quiet_[kMax] = {};   // alerts the user has already seen
  uint32_t helloAt_ = 0;

  bool menu_ = false;
  Id rows_[kMax] = {};    // order frozen while the menu is open
  int rowCount_ = 0, scroll_ = 0;
};
