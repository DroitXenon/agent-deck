#include "GitHubWidget.h"
#include "../Draw.h"
#include "../Theme.h"

using namespace theme;

namespace {
constexpr int kX = 16, kW = kScreenW - 2 * kX, kRight = kX + kW;
constexpr int kColW = 134, kCol2 = kRight - kColW;
// Contribution levels, none to most, as on github.com in dark mode.
constexpr uint32_t kLevels[] = {0x24282E, 0x0E4429, 0x006D32, 0x26A641, 0x39D353};
constexpr uint32_t kBright = kLevels[4], kPastBar = kLevels[2];

void row(M5Canvas& g, int x, int y, const char* label, int value) {
  char v[12];
  snprintf(v, sizeof v, "%d", value);
  g.setFont(&fonts::DejaVu12);
  g.setTextDatum(top_left);
  g.setTextColor(kDim);
  g.drawString(label, x, y);
  g.setTextDatum(top_right);
  g.setTextColor(kText);
  g.drawString(v, x + kColW, y);
}

// A small dim caption.
void caption(M5Canvas& g, const char* text, int x, int y, textdatum_t datum = top_left) {
  g.setFont(&fonts::DejaVu9);
  g.setTextDatum(datum);
  g.setTextColor(kDim);
  g.drawString(text, x, y);
}
}  // namespace

void GitHubWidget::tap(int, int, const AgentState& st) {
  if (st.connected && st.github.known) page_ = (page_ + 1) % kPages;
}

void GitHubWidget::draw(M5Canvas& g, const AgentState& st, uint32_t) {
  const GitHub& h = st.github;
  const char* const titles[kPages] = {"Contributions", "Activity", h.login};
  g.fillSprite(TFT_BLACK);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(top_left);
  g.setTextColor(kText);
  if (!st.connected || !h.known) {
    g.drawString(st.connected ? "GitHub" : "Not connected", kX, 10);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(kDim);
    g.drawString(!st.connected ? "Run on your Mac: deck run" : h.error[0] ? h.error : "No data yet", kX, 40);
    return;
  }
  fitText(g, titles[page_], kX, 10, kW - 44);
  for (int i = 0; i < kPages; i++)
    g.fillCircle(kRight - 4 - (kPages - 1 - i) * 12, 19, 3, i == page_ ? kText : kTrack);
  if (page_ == 0) drawGraph(g, h);
  else if (page_ == 1) drawActivity(g, h);
  else drawProfile(g, h);
}

// A year is too wide for readable squares, so the older half goes on top.
void GitHubWidget::drawGraph(M5Canvas& g, const GitHub& h) {
  static const char* const months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                       "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
  constexpr int kStep = 10, kCell = 8, kCols = GitHub::kMaxWeeks / 2, kGridX = kRight - kCols * kStep + 2;
  constexpr int kTop[] = {52, 146};
  const int days = strlen(h.days), weeks = (days + 6) / 7;
  // Position on a 2 x kCols grid that ends with the current week.
  const int skip = 2 * kCols - weeks;
  for (int i = 0; i < days; i++) {
    if (h.days[i] < '0' || h.days[i] > '4') continue;
    const int col = i / 7 + skip;
    g.fillRect(kGridX + col % kCols * kStep, kTop[col / kCols] + i % 7 * kStep, kCell, kCell,
               kLevels[h.days[i] - '0']);
  }
  for (int i = 0; i < h.monthCount; i++) {
    const int col = h.months[i].week + skip;
    if (col < 2 * kCols)
      caption(g, months[h.months[i].month - 1], kGridX + col % kCols * kStep, kTop[col / kCols] - 12);
  }
  for (int top : kTop)
    for (int d = 1; d < 7; d += 2) caption(g, d == 1 ? "M" : d == 3 ? "W" : "F", kX, top + d * kStep - 1);

  char v[40];
  snprintf(v, sizeof v, "%d in the last year", h.total);
  caption(g, v, kX, 224);
  caption(g, "More", kRight, 224, top_right);
  const int legend = kRight - g.textWidth("More") - 4 - 5 * kStep;
  for (int i = 0; i < 5; i++) g.fillRect(legend + i * kStep, 225, kCell, kCell, kLevels[i]);
  caption(g, "Less", legend - 4, 224, top_right);
}

void GitHubWidget::drawActivity(M5Canvas& g, const GitHub& h) {
  int week = 0, peak = 0;
  for (int i = 0; i < h.recentCount; i++) {
    peak = max(peak, h.recent[i]);
    if (i >= h.recentCount - 7) week += h.recent[i];
  }
  const int today = h.recentCount ? h.recent[h.recentCount - 1] : 0;
  const struct { int x, value; const char* label; } big[] = {
      {kX, today, "today"}, {kCol2, h.streak, "day streak"}};
  for (const auto& b : big) {
    char v[12];
    snprintf(v, sizeof v, "%d", b.value);
    g.setFont(&fonts::DejaVu24);
    g.setTextDatum(top_left);
    g.setTextColor(kText);
    g.drawString(v, b.x, 38);
    const int after = b.x + g.textWidth(v) + 8;
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(kDim);
    g.drawString(b.label, after, 48);
  }

  row(g, kX, 72, "Last 7 days", week);
  row(g, kX, 90, "Last year", h.total);
  row(g, kX, 108, "Best day", h.best);
  row(g, kX, 126, "Longest streak", h.longest);
  row(g, kCol2, 72, "Commits", h.commits);
  row(g, kCol2, 90, "Pull requests", h.prs);
  row(g, kCol2, 108, "Reviews", h.reviews);
  row(g, kCol2, 126, "Issues", h.issues);

  constexpr int kBase = 230, kChartH = 62, kStep = kW / GitHub::kRecent;
  char v[24];
  snprintf(v, sizeof v, "Peak %d", peak);
  caption(g, "Last 4 weeks", kX, 152);
  caption(g, v, kRight, 152, top_right);
  for (int i = 0; i < h.recentCount; i++) {
    if (h.recent[i] <= 0) continue;
    const int bar = max(1, (int)((int64_t)h.recent[i] * kChartH / peak));
    g.fillRect(kX + 4 + i * kStep, kBase - bar, kStep - 2, bar, i == h.recentCount - 1 ? kBright : kPastBar);
  }
  g.drawFastHLine(kX, kBase, kW, kTrack);
}

void GitHubWidget::drawProfile(M5Canvas& g, const GitHub& h) {
  row(g, kX, 44, "Followers", h.followers);
  row(g, kX, 64, "Stars", h.stars);
  row(g, kX, 84, "Public repos", h.repos);
  row(g, kCol2, 44, "Open PRs", h.openPrs);
  row(g, kCol2, 64, "To review", h.toReview);
  row(g, kCol2, 84, "Joined", h.since);

  caption(g, "Main language of public repos", kX, 114);
  constexpr int kBarX = kX + 124, kBarW = kRight - kBarX - 30;
  for (int i = 0; i < h.languageCount; i++) {
    const int y = 132 + i * 20;
    const Language& l = h.languages[i];
    g.setFont(&fonts::DejaVu12);
    g.setTextDatum(top_left);
    g.setTextColor(kText);
    fitText(g, l.name, kX, y, 116);
    char v[12];
    snprintf(v, sizeof v, "%d", l.repos);
    g.setTextDatum(top_right);
    g.drawString(v, kRight, y);
    g.fillRect(kBarX, y + 3, kBarW, 6, kTrack);
    g.fillRect(kBarX, y + 3, max(1, kBarW * l.repos / max(1, h.languages[0].repos)), 6, kLevels[3]);
  }
}
