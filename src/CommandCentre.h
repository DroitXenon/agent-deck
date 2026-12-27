#pragma once
#include <M5Unified.h>
#include "AgentState.h"
#include "Settings.h"

// Panel pulled down from the top: brightness, volume, battery, connection.
class CommandCentre {
 public:
  explicit CommandCentre(Settings& settings) : settings_(settings) {}
  void draw(M5Canvas& g, const AgentState& state, uint32_t now);
  bool grab(int x, int y);  // true when the touch lands on a slider
  void slide(int x);
  void release();

 private:
  void slider(M5Canvas& g, int y, const char* label, int value);
  Settings& settings_;
  int active_ = -1;  // 0 brightness, 1 volume
  int battery_ = -1;
  bool charging_ = false;
  uint32_t batteryAt_ = 0;
};
