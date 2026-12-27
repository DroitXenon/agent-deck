#pragma once
#include <M5Unified.h>
#include "AgentState.h"

// One full-screen page. Pages read AgentState and never talk to the bridge.
class Page {
 public:
  virtual ~Page() = default;
  virtual void enter() {}                                        // became visible
  virtual void update(const AgentState& state, uint32_t now) {}  // every loop
  virtual void draw(const AgentState& state, uint32_t now) = 0;  // every frame
  virtual void screenshot(Print& out) {}  // 320x240 RGB565, big endian; demo build only
  virtual void tap(int x, int y, const AgentState& state) {}
};
