#include "SessionWidget.h"
#include "../Mascot.h"
#include "../Theme.h"

using namespace theme;

namespace {
constexpr int kLeftW = 120, kRightW = kScreenW - kLeftW, kX = kLeftW + 12;
constexpr int kHeadH = 36, kRowH = 40;  // menu
constexpr uint32_t kHelloMs = 1300;

void formatDuration(char* out, size_t n, int32_t s) {
  if (s < 60) snprintf(out, n, "%ds", (int)s);
  else if (s < 3600) snprintf(out, n, "%dm %02ds", (int)(s / 60), (int)(s % 60));
  else if (s < 86400) snprintf(out, n, "%dh %02dm", (int)(s / 3600), (int)(s % 3600 / 60));
  else snprintf(out, n, "%dd %dh", (int)(s / 86400), (int)(s % 86400 / 3600));
}

// Draws text, shortened with ".." when it is wider than maxW.
void fitText(M5Canvas& g, const char* text, int x, int y, int maxW) {
  char buf[48];
  strlcpy(buf, text, sizeof buf);
  int n = strlen(buf);
  if (g.textWidth(buf) > maxW) {
    while (n > 1) {
      buf[--n] = 0;
      char probe[52];
      snprintf(probe, sizeof probe, "%s..", buf);
      if (g.textWidth(probe) <= maxW) { strlcpy(buf, probe, sizeof buf); break; }
    }
  }
  g.drawString(buf, x, y);
}
}  // namespace

// ---- Which session to show ----

static const Session* findSession(const AgentState& st, const char* id) {
  for (int i = 0; i < st.count; i++)
    if (!strcmp(st.sessions[i].id, id)) return &st.sessions[i];
  return nullptr;
}

bool SessionWidget::quieted(const Session& s) const {
  for (auto& q : quiet_)
    if (q[0] && !strcmp(q, s.id)) return true;
  return false;
}

// A new alert from the same session has to be loud again.
void SessionWidget::forgetOldAlerts(const AgentState& st) {
  for (auto& q : quiet_) {
    const Session* s = q[0] ? findSession(st, q) : nullptr;
    if (!s || s->status != Status::Input) q[0] = 0;
  }
}

// An unseen alert wins, then the chosen task, then the most recently active.
const Session* SessionWidget::pick(const AgentState& st) const {
  if (!st.connected || !st.count) return nullptr;
  for (int i = 0; i < st.count; i++)
    if (st.sessions[i].status == Status::Input && !quieted(st.sessions[i])) return &st.sessions[i];
  const Session* chosen = chosen_[0] ? findSession(st, chosen_) : nullptr;
  return chosen ? chosen : &st.sessions[0];
}

// ---- Touch ----

void SessionWidget::tap(int, int y, const AgentState& st) {
  if (menu_) {
    const int row = y < kHeadH ? -1 : (y - kHeadH + scroll_) / kRowH;
    if (row > rowCount_) return;
    if (row == 0) chosen_[0] = 0;
    if (row > 0) strlcpy(chosen_, rows_[row - 1], sizeof chosen_);
    menu_ = false;  // the header closes without choosing
    return;
  }
  const Session* s = pick(st);
  if (s && s->status == Status::Input && !quieted(*s)) {
    for (auto& q : quiet_)
      if (!q[0]) { strlcpy(q, s->id, sizeof q); break; }
    return;
  }
  helloAt_ = millis();
}

void SessionWidget::longPress(int, int, const AgentState& st) {
  if (!st.connected || !st.count) return;
  rowCount_ = st.count;
  for (int i = 0; i < st.count; i++) strlcpy(rows_[i], st.sessions[i].id, sizeof rows_[i]);
  scroll_ = 0;
  menu_ = true;
}

void SessionWidget::scroll(int dy) {
  const int most = max(0, (rowCount_ + 1) * kRowH - (kScreenH - kHeadH));
  scroll_ = constrain(scroll_ - dy, 0, most);
}

// ---- Drawing ----

void SessionWidget::draw(M5Canvas& g, const AgentState& st, uint32_t now) {
  forgetOldAlerts(st);
  if (!st.connected) menu_ = false;
  g.fillSprite(TFT_BLACK);
  if (menu_) {
    drawMenu(g, st);
    return;
  }
  const Session* s = pick(st);
  drawLeft(g, st, s, now);
  drawRight(g, st, s, now);
}

void SessionWidget::drawMenu(M5Canvas& g, const AgentState& st) {
  for (int i = 0; i <= rowCount_; i++) {
    const int y = kHeadH + i * kRowH - scroll_;
    if (y + kRowH <= kHeadH || y >= kScreenH) continue;
    const Session* s = i ? findSession(st, rows_[i - 1]) : nullptr;
    const bool on = i ? !strcmp(chosen_, rows_[i - 1]) : !chosen_[0];
    if (on) g.fillRoundRect(6, y + 2, kScreenW - 12, kRowH - 4, 6, kTrack);
    g.setFont(&fonts::DejaVu12);
    g.setTextDatum(top_left);
    g.setTextColor(i && !s ? kDim : kText);
    fitText(g, i ? (s ? s->project : "Closed") : "Automatic", 32, y + 6, 180);
    g.fillCircle(18, y + kRowH / 2, 4, i ? statusColor(s ? s->status : Status::Asleep) : kCoral);
    g.setFont(&fonts::DejaVu9);
    g.setTextColor(kDim);
    fitText(g, i ? (s ? s->branch : "") : "Most recent task", 32, y + 24, 180);
    if (s) {
      g.setTextDatum(middle_right);
      g.setTextColor(statusColor(s->status));
      g.setFont(&fonts::DejaVu12);
      g.drawString(statusLabel(s->status), kScreenW - 16, y + kRowH / 2);
    }
  }
  g.fillRect(0, 0, kScreenW, kHeadH, TFT_BLACK);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(top_left);
  g.setTextColor(kText);
  g.drawString("Choose a task", 12, 9);
  g.setFont(&fonts::DejaVu12);
  g.setTextDatum(top_right);
  g.setTextColor(kDim);
  g.drawString("Close", kScreenW - 14, 12);
}

void SessionWidget::drawLeft(M5Canvas& g, const AgentState& st, const Session* s, uint32_t now) {
  const Status status = !st.connected ? Status::Asleep : s ? s->status : Status::Idle;
  const bool loud = s && status == Status::Input && !quieted(*s);
  if (loud && (now / 500) % 2)
    for (int i = 0; i < 3; i++) g.drawRect(i, i, kLeftW - 2 * i, kScreenH - 2 * i, kAmber);
  drawMascot(g, kLeftW / 2, 160, status, now, kBg, helloAt_ && now - helloAt_ < kHelloMs);
  g.setFont(&fonts::DejaVu12);
  g.setTextDatum(middle_center);
  g.setTextColor(statusColor(status));
  g.drawString(statusLabel(status), kLeftW / 2, 190);
  // One dot per session, the visible one bright.
  if (st.connected && st.count > 1) {
    int x = kLeftW / 2 - (st.count - 1) * 6;
    for (int i = 0; i < st.count; i++)
      g.fillCircle(x + i * 12, 216, 3, &st.sessions[i] == s ? kText : statusColor(st.sessions[i].status));
  }
}

void SessionWidget::bar(M5Canvas& g, int y, const char* label, int pct, const char* note) {
  g.setFont(&fonts::DejaVu9);
  g.setTextDatum(top_left);
  g.setTextColor(kDim);
  g.drawString(label, kX, y);
  char v[40];
  if (pct < 0) strlcpy(v, "--", sizeof v);
  else if (note && *note) snprintf(v, sizeof v, "%d%%  %s", pct, note);
  else snprintf(v, sizeof v, "%d%%", pct);
  g.setTextDatum(top_right);
  g.setTextColor(kText);
  g.drawString(v, kScreenW - 12, y);
  const int w = kRightW - 24;
  g.fillRoundRect(kX, y + 13, w, 6, 3, kTrack);
  if (pct > 0) {
    uint32_t c = pct >= 90 ? kRed : pct >= 70 ? kAmber : kCoral;
    g.fillRoundRect(kX, y + 13, max(6, w * min(pct, 100) / 100), 6, 3, c);
  }
  g.setTextDatum(top_left);
}

void SessionWidget::drawRight(M5Canvas& g, const AgentState& st, const Session* s, uint32_t now) {
  g.setTextDatum(top_left);
  const int w = kRightW - 24;

  g.setFont(&fonts::DejaVu18);
  g.setTextColor(kText);
  fitText(g, s ? s->project : st.connected ? "No sessions" : "Not connected", kX, 10, w);
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kDim);
  if (!s) {
    g.drawString(st.connected ? "Start Claude Code" : "Run on your Mac:", kX, 40);
    if (!st.connected) g.drawString("deck run", kX, 58);
  } else {
    fitText(g, s->branch[0] ? s->branch : "no branch", kX, 33, w);
    g.setTextColor(kCoral);
    fitText(g, s->model[0] ? s->model : "Claude", kX, 50, w);

    // Status box: current activity on top, time in this turn below.
    const uint32_t c = statusColor(s->status);
    const bool alert = s->status == Status::Input;
    if (alert) g.fillRoundRect(kLeftW + 10, 70, kRightW - 20, 44, 6, !quieted(*s) && (now / 500) % 2 ? kAmber : 0xB88315);
    else g.drawRoundRect(kLeftW + 10, 70, kRightW - 20, 44, 6, c);
    char line[48];
    if (alert && s->tool[0]) snprintf(line, sizeof line, "%s: %s", statusLabel(s->status), s->tool);
    else strlcpy(line, s->tool[0] ? s->tool : statusLabel(s->status), sizeof line);
    g.setTextColor(alert ? kBg : c);
    fitText(g, line, kLeftW + 20, 76, kRightW - 40);
    char t[24] = "";
    int32_t secs = s->running ? (int32_t)((now - s->startedMs) / 1000) : s->elapsed;
    if (secs >= 0) formatDuration(t, sizeof t, secs);
    g.setTextColor(alert ? kBg : kText);
    g.drawString(t, kLeftW + 20, 94);
  }

  bar(g, 124, "Context", s ? s->context : -1, "");
  const uint32_t age = (now - st.receivedMs) / 1000;
  const struct { int y; const char* label; const Limit& l; } rows[] = {
      {152, "5 hour", st.fiveHour}, {180, "7 day", st.sevenDay}};
  for (auto& r : rows) {
    char d[20], note[32] = "";
    if (r.l.resetsIn >= 0) {
      formatDuration(d, sizeof d, max<int32_t>(0, r.l.resetsIn - (int32_t)age));
      snprintf(note, sizeof note, "in %s", d);
    }
    bar(g, r.y, r.label, r.l.used, note);
  }

  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kDim);
  g.drawString("Session cost", kX, 214);
  char cost[16] = "--";
  if (s && s->cost >= 0) snprintf(cost, sizeof cost, "$%.2f", s->cost);
  g.setTextDatum(top_right);
  g.setTextColor(kText);
  g.drawString(cost, kScreenW - 12, 214);
}
