#pragma once
#include <M5Unified.h>
#include "AgentState.h"

constexpr int kScreenW = 320, kScreenH = 240;

// One full-screen widget. The shell owns swipes; a widget gets taps and long
// presses, and decides what they mean. Widgets only read AgentState.
class Widget {
 public:
  virtual ~Widget() = default;
  virtual const char* name() const = 0;
  // Draws the whole 320x240 picture. Also used for the small overview tiles.
  virtual void draw(M5Canvas& g, const AgentState& state, uint32_t now) = 0;
  virtual void tap(int x, int y, const AgentState& state) {}
  virtual void longPress(int x, int y, const AgentState& state) {}
  // While true (a menu is open) up/down drags go to scroll() and the shell's
  // own swipes are off.
  virtual bool modal() const { return false; }
  virtual void scroll(int dy) {}
};
