#include "PageManager.h"

void PageManager::add(Page* page) {
  if (count_ < kMaxPages) pages_[count_++] = page;
}

void PageManager::begin() {
  if (count_) pages_[current_]->enter();
}

void PageManager::loop(const AgentState& state) {
  if (!count_) return;
  uint32_t now = millis();

  if (M5.Touch.getCount() || M5.Touch.getDetail().wasReleased()) {
    auto t = M5.Touch.getDetail();
    if (t.wasFlicked() && abs(t.distanceX()) > 50 && abs(t.distanceX()) > abs(t.distanceY())) {
      if (count_ > 1) {
        current_ = (current_ + (t.distanceX() < 0 ? 1 : count_ - 1)) % count_;
        pages_[current_]->enter();
        lastFrame_ = 0;
      }
    } else if (t.wasClicked()) {
      pages_[current_]->tap(t.x, t.y, state);
    }
  }

  pages_[current_]->update(state, now);
  if (now - lastFrame_ >= kFrameMs) {
    lastFrame_ = now;
    pages_[current_]->draw(state, now);
  }
}
