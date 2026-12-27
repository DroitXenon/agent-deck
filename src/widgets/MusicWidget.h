#pragma once
#include "../Widget.h"

// The track playing on the Mac. Tap: switch between Apple Music and Spotify.
// The choice is kept across restarts.
class MusicWidget : public Widget {
 public:
  const char* name() const override { return "Music"; }
  void draw(M5Canvas& g, const AgentState& state, uint32_t now) override;
  void tap(int x, int y, const AgentState& state) override;

 private:
  void drawTrack(M5Canvas& g, const Player& p, uint32_t age);
  bool loaded_ = false, spotify_ = false;
};
