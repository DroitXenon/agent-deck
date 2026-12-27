#pragma once
#include "CommandCentre.h"
#include "Settings.h"
#include "Widget.h"

// Owns the screen and all swipes:
//   left / right  previous or next widget
//   up            overview of all widgets
//   down          command centre
// Taps and long presses go to the visible widget.
class Shell {
 public:
  void add(Widget* widget);
  void begin();
  void loop(const AgentState& state);
  void screenshot(Print& out);  // 320x240 RGB565, big endian
  uint32_t frameTime() const { return frameTime_; }
  uint32_t drawTime() const { return drawTime_; }

  // Demo build: replaces the touch panel until release() is called.
  void fakeTouch(bool down, int x, int y) { fake_ = true; fakeDown_ = down; fakeX_ = x; fakeY_ = y; }
  void releaseFake() { fake_ = false; }

 private:
  enum class Drag : uint8_t { None, Undecided, Widgets, Control, Overview, Slider, Modal, Ignored };
  static constexpr int kMaxWidgets = 9;
  static constexpr uint32_t kFrameMs = 33;

  void touch(bool down, int x, int y, uint32_t now, const AgentState& state);
  void drag(int x, int y, uint32_t now, const AgentState& state);
  void drop(int x, int y, uint32_t now, const AgentState& state);
  void settle();
  void render(const AgentState& state, uint32_t now);
  void drawOverview(const AgentState& state, uint32_t now);
  void present();
  int tileAt(int x, int y) const;
  int columns() const { return count_ <= 4 ? 2 : 3; }
  void chime(const AgentState& state);

  Settings settings_;
  CommandCentre control_{settings_};
  Widget* widgets_[kMaxWidgets] = {};
  int count_ = 0, current_ = 0;

  // frame_ is composed and shown; shown_ remembers what the panel has.
  // The others hold pictures that are reused while something moves.
  M5Canvas frame_{&M5.Display}, shown_{&M5.Display}, a_{&M5.Display}, b_{&M5.Display},
      overview_{&M5.Display};
  int cachedOther_ = -1;            // widget in b_ during a swipe, -1 when stale
  bool controlCached_ = false;
  uint32_t overviewAt_ = 0;         // when overview_ was drawn, 0 when stale
  bool ready_ = false;

  Drag drag_ = Drag::None;
  bool wasDown_ = false;
  int x0_ = 0, y0_ = 0, x_ = 0, y_ = 0;
  uint32_t t0_ = 0;

  // Animated positions in pixels: widget offset, and how far each panel is in.
  float slide_ = 0, controlPos_ = 0, overviewPos_ = 0;
  bool controlOpen_ = false, overviewOpen_ = false;

  uint32_t lastFrame_ = 0, frameTime_ = 0, drawTime_ = 0;
  int alerts_ = 0;
  bool fake_ = false, fakeDown_ = false;
  int fakeX_ = 0, fakeY_ = 0;
};
