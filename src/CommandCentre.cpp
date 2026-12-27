#include "CommandCentre.h"
#include "Theme.h"
#include "Widget.h"

using namespace theme;

namespace {
constexpr int kX = 16, kW = kScreenW - 32, kSliderH = 40;
constexpr int kRowY[2] = {58, 132};
}  // namespace

void CommandCentre::slider(M5Canvas& g, int y, const char* label, int value) {
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kDim);
  g.setTextDatum(top_left);
  g.drawString(label, kX, y - 18);
  char v[8];
  if (value) snprintf(v, sizeof v, "%d%%", value);
  else strlcpy(v, "Off", sizeof v);
  g.setTextColor(kText);
  g.setTextDatum(top_right);
  g.drawString(v, kX + kW, y - 18);
  g.fillRoundRect(kX, y, kW, kSliderH, 10, kTrack);
  if (value) g.fillRoundRect(kX, y, max(20, kW * value / 100), kSliderH, 10, kCoral);
}

void CommandCentre::draw(M5Canvas& g, const AgentState& st, uint32_t now) {
  if (!batteryAt_ || now - batteryAt_ > 5000) {
    batteryAt_ = now;
    battery_ = M5.Power.getBatteryLevel();
    charging_ = M5.Power.isCharging() == m5::Power_Class::is_charging;
  }
  g.fillSprite(TFT_BLACK);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(top_left);
  g.setTextColor(kText);
  g.drawString("Command centre", kX, 10);
  slider(g, kRowY[0], "Brightness", settings_.brightness);
  slider(g, kRowY[1], "Volume", settings_.volume);

  g.setFont(&fonts::DejaVu12);
  g.setTextDatum(top_left);
  g.fillCircle(kX + 4, 196, 4, st.connected ? kGreen : kRed);
  g.setTextColor(kText);
  g.drawString(st.connected ? "Mac connected" : "Mac not connected", kX + 16, 190);
  if (battery_ >= 0) {
    char b[32];
    snprintf(b, sizeof b, "%s%d%%", charging_ ? "Charging " : "Battery ", battery_);
    g.setTextDatum(top_right);
    g.setTextColor(kDim);
    g.drawString(b, kX + kW, 190);
  }
  g.fillRoundRect(kScreenW / 2 - 24, 226, 48, 5, 2, kTrack);  // swipe-up handle
}

bool CommandCentre::grab(int x, int y) {
  active_ = -1;
  for (int i = 0; i < 2; i++)
    if (y >= kRowY[i] - 4 && y < kRowY[i] + kSliderH + 4) active_ = i;
  if (active_ >= 0) slide(x);
  return active_ >= 0;
}

void CommandCentre::slide(int x) {
  const int v = constrain((x - kX) * 100 / kW, 0, 100);
  if (active_ == 0) settings_.brightness = max(5, v);  // never fully dark
  if (active_ == 1) settings_.volume = v < 3 ? 0 : v;
  settings_.apply();
}

void CommandCentre::release() {
  if (active_ == 1 && settings_.volume) M5.Speaker.tone(880, 80);
  if (active_ >= 0) settings_.save();
  active_ = -1;
}
