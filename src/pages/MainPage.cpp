#include "MainPage.h"
#include "../Mascot.h"
#include "../Theme.h"

using namespace theme;

namespace {
constexpr uint32_t kPinMs = 60000;  // a tapped session stays up this long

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

void MainPage::enter() {
  if (!ready_) {
    for (auto* c : {&left_, &right_}) { c->setPsram(true); c->setColorDepth(16); }
    ready_ = left_.createSprite(kLeftW, kH) && right_.createSprite(kRightW, kH);
    if (!ready_) M5.Display.drawString("Out of memory", 10, 10);
  }
  lastRevision_ = UINT32_MAX;
}

// Anything needing input wins, then a recent tap, then the bridge's order
// (most recently active first).
const Session* MainPage::pick(const AgentState& st) const {
  if (!st.connected || !st.count) return nullptr;
  const Session* tapped = nullptr;
  if (pinned_[0] && millis() - pinnedAt_ < kPinMs)
    for (int i = 0; i < st.count; i++)
      if (!strcmp(st.sessions[i].id, pinned_)) tapped = &st.sessions[i];
  if (tapped && tapped->status == Status::Input) return tapped;
  for (int i = 0; i < st.count; i++)
    if (st.sessions[i].status == Status::Input) return &st.sessions[i];
  return tapped ? tapped : &st.sessions[0];
}

void MainPage::tap(int, int, const AgentState& st) {
  if (st.count < 2) return;
  const Session* cur = pick(st);
  if (!cur) return;
  int next = (int)(cur - st.sessions + 1) % st.count;
  strlcpy(pinned_, st.sessions[next].id, sizeof pinned_);
  pinnedAt_ = millis();
  lastRevision_ = UINT32_MAX;
}

void MainPage::draw(const AgentState& st, uint32_t now) {
  if (!ready_) return;
  const Session* s = pick(st);
  drawLeft(st, s, now);
  // The input state pulses, so it redraws faster than the once-a-second clock.
  uint32_t every = s && s->status == Status::Input ? 100 : 1000;
  if (st.revision != lastRevision_ || now - lastRight_ >= every) {
    lastRevision_ = st.revision;
    lastRight_ = now;
    drawRight(st, s, now);
  }
}

void MainPage::drawLeft(const AgentState& st, const Session* s, uint32_t now) {
  auto& g = left_;
  const Status status = !st.connected ? Status::Asleep : s ? s->status : Status::Idle;
  g.fillSprite(TFT_BLACK);
  if (status == Status::Input && (now / 500) % 2)
    for (int i = 0; i < 3; i++) g.drawRect(i, i, kLeftW - 2 * i, kH - 2 * i, kAmber);
  drawMascot(g, kLeftW / 2, 160, status, now, kBg);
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
  g.pushSprite(0, 0);
}

void MainPage::bar(int y, const char* label, int pct, const char* note) {
  auto& g = right_;
  g.setFont(&fonts::DejaVu9);
  g.setTextDatum(top_left);
  g.setTextColor(kDim);
  g.drawString(label, 12, y);
  char v[40];
  if (pct < 0) strlcpy(v, "--", sizeof v);
  else if (note && *note) snprintf(v, sizeof v, "%d%%  %s", pct, note);
  else snprintf(v, sizeof v, "%d%%", pct);
  g.setTextDatum(top_right);
  g.setTextColor(kText);
  g.drawString(v, kRightW - 12, y);
  const int w = kRightW - 24;
  g.fillRoundRect(12, y + 13, w, 6, 3, kTrack);
  if (pct > 0) {
    uint32_t c = pct >= 90 ? kRed : pct >= 70 ? kAmber : kCoral;
    g.fillRoundRect(12, y + 13, max(6, w * min(pct, 100) / 100), 6, 3, c);
  }
  g.setTextDatum(top_left);
}

void MainPage::drawRight(const AgentState& st, const Session* s, uint32_t now) {
  auto& g = right_;
  g.fillSprite(TFT_BLACK);
  g.setTextDatum(top_left);
  const int w = kRightW - 24;

  g.setFont(&fonts::DejaVu18);
  g.setTextColor(kText);
  fitText(g, s ? s->project : st.connected ? "No sessions" : "Not connected", 12, 10, w);
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kDim);
  if (!s) {
    g.drawString(st.connected ? "Start Claude Code" : "Run on your Mac:", 12, 40);
    if (!st.connected) g.drawString("deck run", 12, 58);
  } else {
    fitText(g, s->branch[0] ? s->branch : "no branch", 12, 33, w);
    g.setTextColor(kCoral);
    fitText(g, s->model[0] ? s->model : "Claude", 12, 50, w);

    // Status box: current activity on top, time in this turn below.
    const uint32_t c = statusColor(s->status);
    const bool alert = s->status == Status::Input;
    if (alert) g.fillRoundRect(10, 70, kRightW - 20, 44, 6, (now / 500) % 2 ? kAmber : 0xB88315);
    else g.drawRoundRect(10, 70, kRightW - 20, 44, 6, c);
    char line[48];
    if (alert && s->tool[0]) snprintf(line, sizeof line, "%s: %s", statusLabel(s->status), s->tool);
    else strlcpy(line, s->tool[0] ? s->tool : statusLabel(s->status), sizeof line);
    g.setTextColor(alert ? kBg : c);
    fitText(g, line, 20, 76, kRightW - 40);
    char t[24] = "";
    int32_t secs = s->running ? (int32_t)((now - s->startedMs) / 1000) : s->elapsed;
    if (secs >= 0) formatDuration(t, sizeof t, secs);
    g.setTextColor(alert ? kBg : kText);
    g.drawString(t, 20, 94);
  }

  bar(124, "Context", s ? s->context : -1, "");
  const uint32_t age = (now - st.receivedMs) / 1000;
  const struct { int y; const char* label; const Limit& l; } rows[] = {
      {152, "5 hour", st.fiveHour}, {180, "7 day", st.sevenDay}};
  for (auto& r : rows) {
    char d[20], note[32] = "";
    if (r.l.resetsIn >= 0) {
      formatDuration(d, sizeof d, max<int32_t>(0, r.l.resetsIn - (int32_t)age));
      snprintf(note, sizeof note, "in %s", d);
    }
    bar(r.y, r.label, r.l.used, note);
  }

  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kDim);
  g.drawString("Session cost", 12, 214);
  char cost[16] = "--";
  if (s && s->cost >= 0) snprintf(cost, sizeof cost, "$%.2f", s->cost);
  g.setTextDatum(top_right);
  g.setTextColor(kText);
  g.drawString(cost, kRightW - 12, 214);
  g.pushSprite(kLeftW, 0);
}

void MainPage::screenshot(Print& out) {
  if (!ready_) return;
  // Sprites hold big-endian RGB565, so send both halves row by row.
  auto* l = (const uint8_t*)left_.getBuffer();
  auto* r = (const uint8_t*)right_.getBuffer();
  for (int y = 0; y < kH; y++) {
    out.write(l + y * kLeftW * 2, kLeftW * 2);
    out.write(r + y * kRightW * 2, kRightW * 2);
  }
}
