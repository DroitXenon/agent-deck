#include "Shell.h"
#include "Theme.h"

namespace {
constexpr int kSlop = 12;           // movement before a touch becomes a swipe
constexpr uint32_t kLongMs = 500;
constexpr uint32_t kQuickMs = 300;  // a swipe this short needs less distance

bool farEnough(int distance, uint32_t took, int slow) {
  return distance > (took < kQuickMs ? 30 : slow);
}

float ease(float value, float target) {
  const float next = value + (target - value) * 0.42f;
  return fabsf(target - next) < 2 ? target : next;
}
}  // namespace

void Shell::add(Widget* widget) {
  if (count_ < kMaxWidgets) widgets_[count_++] = widget;
}

void Shell::begin() {
  settings_.load();
  settings_.apply();
  ready_ = true;
  for (auto* c : {&frame_, &shown_, &a_, &b_, &overview_}) {
    c->setPsram(c != &frame_);  // internal memory is much faster to draw in
    c->setColorDepth(16);
    if (!c->createSprite(kScreenW, kScreenH)) {
      c->setPsram(true);
      ready_ = c->createSprite(kScreenW, kScreenH) && ready_;
    }
  }
  if (!ready_) {
    M5.Display.drawString("Out of memory", 10, 10);
    return;
  }
  shown_.fillSprite(TFT_BLACK);
  M5.Display.fillScreen(TFT_BLACK);  // matches the empty shown_
}

void Shell::loop(const AgentState& state) {
  if (!count_ || !ready_) return;
  const uint32_t now = millis();
  if (fake_) {
    touch(fakeDown_, fakeX_, fakeY_, now, state);
  } else {
    auto t = M5.Touch.getDetail();
    touch(t.isPressed(), t.x, t.y, now, state);
  }
  chime(state);
  if (now - lastFrame_ >= kFrameMs) {
    lastFrame_ = now;
    settle();
    render(state, now);
    frameTime_ = millis() - now;
  }
}

// ---- Gestures ----

void Shell::touch(bool down, int x, int y, uint32_t now, const AgentState& st) {
  if (down && !wasDown_) {
    x0_ = x_ = x;
    y0_ = y_ = y;
    t0_ = now;
    drag_ = controlOpen_ && control_.grab(x, y) ? Drag::Slider : Drag::Undecided;
  } else if (down) {
    drag(x, y, now, st);
    x_ = x;
    y_ = y;
  } else if (wasDown_) {
    drop(x_, y_, now, st);  // the panel gives no position on release
    drag_ = Drag::None;
  }
  wasDown_ = down;
}

void Shell::drag(int x, int y, uint32_t now, const AgentState& st) {
  const int dx = x - x0_, dy = y - y0_;
  Widget* w = widgets_[current_];
  if (drag_ == Drag::Undecided) {
    if (abs(dx) > kSlop || abs(dy) > kSlop) {
      const bool sideways = abs(dx) > abs(dy);
      if (controlOpen_) drag_ = sideways ? Drag::Ignored : Drag::Control;
      else if (overviewOpen_) drag_ = sideways ? Drag::Ignored : Drag::Overview;
      else if (w->modal()) drag_ = sideways ? Drag::Ignored : Drag::Modal;
      else if (sideways) drag_ = Drag::Widgets;
      else drag_ = dy > 0 ? Drag::Control : Drag::Overview;
    } else if (now - t0_ >= kLongMs) {
      drag_ = Drag::Ignored;
      if (!controlOpen_ && !overviewOpen_ && !w->modal()) w->longPress(x0_, y0_, st);
    }
  }
  switch (drag_) {
    case Drag::Widgets:  slide_ = count_ > 1 ? dx : dx / 4; break;  // springy with one widget
    case Drag::Control:  controlPos_ = constrain((controlOpen_ ? kScreenH : 0) + dy, 0, kScreenH); break;
    case Drag::Overview: overviewPos_ = constrain((overviewOpen_ ? kScreenH : 0) - dy, 0, kScreenH); break;
    case Drag::Slider:   control_.slide(x); break;
    case Drag::Modal:    w->scroll(y - y_); break;
    default: break;
  }
}

void Shell::drop(int x, int y, uint32_t now, const AgentState& st) {
  const int dx = x - x0_, dy = y - y0_;
  const uint32_t took = now - t0_;
  switch (drag_) {
    case Drag::Undecided:
      if (controlOpen_) {
        if (y0_ > 210) controlOpen_ = false;
      } else if (overviewOpen_) {
        const int tile = tileAt(x0_, y0_);
        if (tile >= 0) {
          current_ = tile;
          overviewAt_ = 0;
          overviewOpen_ = false;
        }
      } else {
        widgets_[current_]->tap(x0_, y0_, st);
      }
      break;
    case Drag::Widgets:
      if (count_ > 1 && farEnough(abs(dx), took, 100)) {
        current_ = (current_ + (dx < 0 ? 1 : count_ - 1)) % count_;
        slide_ += dx < 0 ? kScreenW : -kScreenW;
      }
      break;
    case Drag::Control:
      if (farEnough(controlOpen_ ? -dy : dy, took, 80)) controlOpen_ = !controlOpen_;
      break;
    case Drag::Overview:
      if (farEnough(overviewOpen_ ? dy : -dy, took, 80)) overviewOpen_ = !overviewOpen_;
      break;
    case Drag::Slider: control_.release(); break;
    default: break;
  }
}

// Whatever the finger is not holding moves towards its resting place.
void Shell::settle() {
  if (drag_ != Drag::Widgets) slide_ = ease(slide_, 0);
  if (drag_ != Drag::Control) controlPos_ = ease(controlPos_, controlOpen_ ? kScreenH : 0);
  if (drag_ != Drag::Overview) overviewPos_ = ease(overviewPos_, overviewOpen_ ? kScreenH : 0);
}

// ---- Drawing ----

void Shell::render(const AgentState& st, uint32_t now) {
  const int slide = lroundf(slide_);
  if (slide == 0) cachedOther_ = -1;
  if (controlPos_ <= 0) controlCached_ = false;
  if (overviewPos_ <= 0) overviewAt_ = 0;

  if (controlPos_ >= kScreenH) {
    control_.draw(frame_, st, now);
    controlCached_ = false;
  } else if (overviewPos_ >= kScreenH) {
    if (now - overviewAt_ > 1000 && drag_ == Drag::None) drawOverview(st, now);
    overview_.pushSprite(&frame_, 0, 0);
  } else {
    if (slide == 0) {
      widgets_[current_]->draw(frame_, st, now);
    } else if (count_ == 1) {
      if (cachedOther_ < 0) widgets_[0]->draw(a_, st, now);
      cachedOther_ = 0;
      frame_.fillSprite(TFT_BLACK);
      a_.pushSprite(&frame_, slide, 0);
    } else {
      // a_ is the widget on the left, b_ the one on the right.
      const int left = slide > 0 ? (current_ + count_ - 1) % count_ : current_;
      if (cachedOther_ != left) {
        widgets_[left]->draw(a_, st, now);
        widgets_[(left + 1) % count_]->draw(b_, st, now);
        cachedOther_ = left;
      }
      const int x = slide > 0 ? slide - kScreenW : slide;
      a_.pushSprite(&frame_, x, 0);
      b_.pushSprite(&frame_, x + kScreenW, 0);
      const int dots = kScreenW / 2 - (count_ - 1) * 6;
      for (int i = 0; i < count_; i++)
        frame_.fillCircle(dots + i * 12, 232, 3, i == current_ ? theme::kText : theme::kTrack);
    }
    if (controlPos_ > 0) {
      if (!controlCached_) control_.draw(a_, st, now);
      controlCached_ = true;
      a_.pushSprite(&frame_, 0, lroundf(controlPos_) - kScreenH);
    } else if (overviewPos_ > 0) {
      if (!overviewAt_) drawOverview(st, now);
      overview_.pushSprite(&frame_, 0, kScreenH - lroundf(overviewPos_));
    }
  }
  // Somebody needs the user but the widget showing it is not in view.
  const bool covered = controlOpen_ || overviewOpen_ || current_ != 0;
  if (alerts_ && covered && (now / 500) % 2)
    for (int i = 0; i < 3; i++)
      frame_.drawRect(i, i, kScreenW - 2 * i, kScreenH - 2 * i, theme::kAmber);
  drawTime_ = millis() - now;
  present();
}

// Sends only what changed. Each band of rows is trimmed to its changed columns.
void Shell::present() {
  constexpr int kBand = 16, kStride = kScreenW * 2;
  auto* now = (uint8_t*)frame_.getBuffer();
  auto* old = (uint8_t*)shown_.getBuffer();
  M5.Display.startWrite();
  for (int top = 0; top < kScreenH; top += kBand) {
    int first = kScreenW, last = -1;
    for (int y = top; y < top + kBand; y++) {
      auto* n = (const uint32_t*)(now + y * kStride);  // two pixels at a time
      auto* o = (const uint32_t*)(old + y * kStride);
      int l = 0, r = kScreenW / 2 - 1;
      while (l <= r && n[l] == o[l]) l++;
      if (l > r) continue;
      while (n[r] == o[r]) r--;
      first = min(first, l * 2);
      last = max(last, r * 2 + 1);
    }
    if (last < 0) continue;
    M5.Display.setClipRect(first, top, last - first + 1, kBand);
    frame_.pushSprite(&M5.Display, 0, 0);
    memcpy(old + top * kStride, now + top * kStride, kBand * kStride);
  }
  M5.Display.clearClipRect();
  M5.Display.endWrite();
}

void Shell::drawOverview(const AgentState& st, uint32_t now) {
  auto& g = overview_;
  const int cols = columns(), cw = kScreenW / cols, ch = kScreenH / cols;
  const float zoom = cols == 2 ? 0.40f : 0.27f;
  const int tw = kScreenW * zoom, th = kScreenH * zoom;
  g.fillSprite(TFT_BLACK);
  g.setFont(cols == 2 ? &fonts::DejaVu12 : &fonts::DejaVu9);
  g.setTextDatum(bottom_center);
  for (int i = 0; i < count_; i++) {
    const int cx = i % cols * cw + cw / 2, top = i / cols * ch + 3;
    widgets_[i]->draw(b_, st, now);
    b_.pushRotateZoom(&g, cx, top + th / 2, 0, zoom, zoom);
    const bool here = i == current_;
    g.drawRoundRect(cx - tw / 2 - 2, top - 2, tw + 4, th + 4, 4, here ? theme::kCoral : theme::kTrack);
    g.setTextColor(here ? theme::kText : theme::kDim);
    g.drawString(widgets_[i]->name(), cx, (i / cols + 1) * ch - 1);
  }
  overviewAt_ = now | 1;
}

int Shell::tileAt(int x, int y) const {
  const int cols = columns();
  const int i = min(y * cols / kScreenH, cols - 1) * cols + min(x * cols / kScreenW, cols - 1);
  return i < count_ ? i : -1;
}

// Two notes when one more session starts waiting for the user.
void Shell::chime(const AgentState& st) {
  int waiting = 0;
  if (st.connected)
    for (int i = 0; i < st.count; i++) waiting += st.sessions[i].status == Status::Input;
  if (waiting > alerts_ && settings_.volume) {
    M5.Speaker.tone(784, 120, 0, true);
    M5.Speaker.tone(1047, 180, 0, false);
  }
  alerts_ = waiting;
}

void Shell::screenshot(Print& out) {
  auto* p = (const uint8_t*)frame_.getBuffer();
  for (int y = 0; y < kScreenH; y++) out.write(p + y * kScreenW * 2, kScreenW * 2);
}
