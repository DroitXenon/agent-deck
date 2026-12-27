#include "UsageWidget.h"
#include "../Draw.h"
#include "../Theme.h"

using namespace theme;

namespace {
constexpr int kX = 16, kW = kScreenW - 2 * kX, kRight = kX + kW;
constexpr uint32_t kPastBar = 0x7A4535;  // dark coral, the current bar is bright
}  // namespace

void UsageWidget::tap(int, int, const AgentState& st) {
  if (st.connected) page_ = (page_ + 1) % kPages;
}

void UsageWidget::draw(M5Canvas& g, const AgentState& st, uint32_t now) {
  static const char* const titles[kPages] = {"Limits", "Today", "Last 7 days"};
  g.fillSprite(TFT_BLACK);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(top_left);
  g.setTextColor(kText);
  if (!st.connected) {
    g.drawString("Not connected", kX, 10);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(kDim);
    g.drawString("Run on your Mac: deck run", kX, 40);
    return;
  }
  g.drawString(titles[page_], kX, 10);
  for (int i = 0; i < kPages; i++)
    g.fillCircle(kRight - 4 - (kPages - 1 - i) * 12, 19, 3, i == page_ ? kText : kTrack);

  if (page_ == 0) {
    const int32_t age = (now - st.receivedMs) / 1000;
    drawLimit(g, 46, "5 hour", st.fiveHour, 5 * 3600, age);
    drawLimit(g, 134, "7 day", st.sevenDay, 7 * 86400, age);
    g.setFont(&fonts::DejaVu9);
    g.setTextDatum(top_left);
    g.setTextColor(kDim);
    g.drawString("White mark: time passed", kX, 220);
  } else if (!st.usage.known) {
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(kDim);
    g.drawString("No data yet", kX, 40);
  } else {
    drawPeriod(g, page_ == 1 ? st.usage.today : st.usage.week, st.usage, page_ == 2);
  }
}

void UsageWidget::drawLimit(M5Canvas& g, int y, const char* label, const Limit& l, int32_t window,
                            int32_t age) {
  const bool known = l.used >= 0 && l.resetsIn >= 0;
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(top_left);
  g.setTextColor(kDim);
  g.drawString(label, kX, y + 4);
  char v[40] = "--";
  if (known) snprintf(v, sizeof v, "%d%%", l.used);
  g.setFont(&fonts::DejaVu24);
  g.setTextDatum(top_right);
  g.setTextColor(kText);
  g.drawString(v, kRight, y);

  g.fillRoundRect(kX, y + 30, kW, 14, 7, kTrack);
  g.setFont(&fonts::DejaVu12);
  g.setTextDatum(top_left);
  g.setTextColor(kDim);
  if (!known) {
    g.drawString("Shown after Claude's next reply", kX, y + 52);
    return;
  }
  if (l.used > 0) {
    const uint32_t c = l.used >= 90 ? kRed : l.used >= 70 ? kAmber : kCoral;
    g.fillRoundRect(kX, y + 30, max(14, kW * l.used / 100), 14, 7, c);
  }
  const int32_t left = constrain(l.resetsIn - age, 0, window), passed = window - left;
  const int mark = kX + (int)((int64_t)(kW - 2) * passed / window);
  g.fillRect(mark, y + 27, 2, 20, kText);

  char d[20];
  formatDuration(d, sizeof d, left);
  snprintf(v, sizeof v, "Resets in %s", d);
  g.drawString(v, kX, y + 52);

  // When the limit runs out if use goes on at the average speed so far.
  g.setTextDatum(top_right);
  if (l.used >= 100) {
    g.setTextColor(kRed);
    g.drawString("Limit reached", kRight, y + 52);
  } else if (l.used > 0 && passed >= window / 20) {  // too early to tell before that
    const int32_t full = (int64_t)(100 - l.used) * passed / l.used;
    if (full < left) {
      formatDuration(d, sizeof d, full);
      snprintf(v, sizeof v, "Full in %s", d);
      g.setTextColor(kAmber);
      g.drawString(v, kRight, y + 52);
    } else {
      g.setTextColor(kGreen);
      g.drawString("Lasts until reset", kRight, y + 52);
    }
  }
}

void UsageWidget::drawPeriod(M5Canvas& g, const Period& p, const Usage& u, bool week) {
  uint64_t total = 0;
  for (uint64_t t : p.tokens) total += t;
  char v[24];
  formatTokens(v, sizeof v, total);
  g.setFont(&fonts::DejaVu24);
  g.setTextDatum(top_left);
  g.setTextColor(kText);
  g.drawString(v, kX, 38);
  const int after = kX + g.textWidth(v) + 8;
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kDim);
  g.drawString("tokens", after, 48);

  // Left: kinds of tokens. Right: models with their share.
  static const char* const kinds[] = {"Input", "Output", "Cache write", "Cache read"};
  constexpr int kColW = 134, kModelX = kRight - kColW;
  for (int i = 0; i < 4; i++) {
    const int y = 72 + i * 18;
    g.setTextDatum(top_left);
    g.setTextColor(kDim);
    g.drawString(kinds[i], kX, y);
    formatTokens(v, sizeof v, p.tokens[i]);
    g.setTextDatum(top_right);
    g.setTextColor(kText);
    g.drawString(v, kX + kColW, y);
  }
  for (int i = 0; i < p.modelCount; i++) {
    const int y = 72 + i * 24;
    const ModelUse& m = p.models[i];
    g.setTextDatum(top_left);
    g.setTextColor(kCoral);
    fitText(g, m.name, kModelX, y, 80);
    formatTokens(v, sizeof v, m.tokens);
    g.setTextDatum(top_right);
    g.setTextColor(kText);
    g.drawString(v, kRight, y);
    g.fillRect(kModelX, y + 16, kColW, 3, kTrack);
    if (total && m.tokens) g.fillRect(kModelX, y + 16, max(1, (int)(kColW * m.tokens / total)), 3, kCoral);
  }

  constexpr int kBase = 223, kChartH = 58;
  const int bars = week ? 7 : 24, step = kW / bars, current = week ? 6 : u.hour;
  g.setFont(&fonts::DejaVu9);
  g.setTextColor(kDim);
  g.setTextDatum(top_left);
  g.drawString(week ? "By day" : "By hour", kX, 150);
  char peak[32];
  formatTokens(v, sizeof v, p.peak);
  snprintf(peak, sizeof peak, "Peak %s", v);
  g.setTextDatum(top_right);
  g.drawString(peak, kRight, 150);
  g.setTextDatum(top_center);
  for (int i = 0; i < bars; i++) {
    const int x = kX + i * step, h = p.bars[i] * kChartH / 100;
    if (p.bars[i]) g.fillRect(x + 1, kBase - max(1, h), step - 3, max(1, h), i == current ? kCoral : kPastBar);
    char label[4] = "";
    if (week) label[0] = "MTWTFSS"[(u.weekday + 1 + i) % 7], label[1] = 0;
    else if (i % 6 == 0) snprintf(label, sizeof label, "%d", i);
    g.setTextColor(i == current ? kText : kDim);
    g.drawString(label, x + step / 2, kBase + 4);
  }
  g.drawFastHLine(kX, kBase, kW, kTrack);
}
