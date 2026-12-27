#include "MusicWidget.h"
#include <Preferences.h>
#include "../Draw.h"

namespace {
constexpr int kX = 16, kW = kScreenW - 2 * kX, kRight = kX + kW;
constexpr uint32_t kWhite = 0xFFFFFF, kGrey = 0x9A9A9A, kTrack = 0x383838;  // black and white only

using Font = lgfx::IFont;
struct Fonts {
  const Font* ascii;
  const Font* world[4];  // Chinese, Japanese, Korean, traditional Chinese
};
const Fonts kLarge = {&fonts::DejaVu24,
                      {&fonts::efontCN_24, &fonts::efontJA_24, &fonts::efontKR_24, &fonts::efontTW_24}};
const Fonts kSmall = {&fonts::DejaVu12,
                      {&fonts::efontCN_16, &fonts::efontJA_16, &fonts::efontKR_16, &fonts::efontTW_16}};

// Next UTF-8 character. The bridge only sends whole ones, of up to 3 bytes.
uint16_t nextChar(const char*& s) {
  const uint8_t c = *s++;
  if (c < 0x80) return c;
  const int more = c >= 0xE0 ? 2 : 1;
  uint16_t code = c & (more == 2 ? 0x0F : 0x1F);
  for (int i = 0; i < more && *s; i++) code = code << 6 | (*s++ & 0x3F);
  return code;
}

// The first font that has every character, or else the one missing the fewest.
void setFontFor(M5Canvas& g, const Fonts& f, const char* text) {
  const Font* best = f.ascii;
  bool ascii = true;
  for (const char* s = text; *s; s++) ascii = ascii && !(*s & 0x80);
  int fewest = ascii ? 0 : INT_MAX;
  for (const Font* font : f.world) {
    if (!fewest) break;
    int missing = 0;
    lgfx::FontMetrics m;
    font->getDefaultMetric(&m);
    for (const char* s = text; *s;) missing += !font->updateFontMetric(&m, nextChar(s));
    if (missing < fewest) { fewest = missing; best = font; }
  }
  g.setFont(best);
}

// Draws up to two lines, broken at a space if there is one. Returns the lines used.
int drawTitle(M5Canvas& g, const char* text, int y, int lineH) {
  if (g.textWidth(text) <= kW) {
    g.drawString(text, kX, y);
    return 1;
  }
  char line[sizeof Player::title];
  int fits = 0, space = 0, width = 0;
  for (const char* s = text; *s;) {
    const int start = s - text;
    nextChar(s);
    const int end = s - text;
    memcpy(line, text + start, end - start);
    line[end - start] = 0;
    width += g.textWidth(line);
    if (width > kW) break;
    if (text[start] == ' ') space = start;
    fits = end;
  }
  const int cut = text[fits] == ' ' || !space ? fits : space;
  memcpy(line, text, cut);
  line[cut] = 0;
  g.drawString(line, kX, y);
  const char* rest = text + cut;
  while (*rest == ' ') rest++;
  fitText(g, rest, kX, y + lineH, kW);
  return 2;
}

void formatTime(char* out, size_t n, int32_t ms) {
  const int s = ms / 1000;
  if (s < 3600) snprintf(out, n, "%d:%02d", s / 60, s % 60);
  else snprintf(out, n, "%d:%02d:%02d", s / 3600, s / 60 % 60, s % 60);
}

void message(M5Canvas& g, const char* title, const char* line1, const char* line2 = "") {
  g.setFont(&fonts::DejaVu18);
  g.setTextColor(kWhite);
  g.drawString(title, kX, 84);
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kGrey);
  g.drawString(line1, kX, 114);
  g.drawString(line2, kX, 132);
}
}  // namespace

void MusicWidget::tap(int, int, const AgentState& st) {
  if (!st.connected) return;
  spotify_ = !spotify_;
  Preferences p;
  if (p.begin("music", false)) {
    p.putBool("spotify", spotify_);
    p.end();
  }
}

void MusicWidget::draw(M5Canvas& g, const AgentState& st, uint32_t now) {
  if (!loaded_) {
    loaded_ = true;
    Preferences p;
    if (p.begin("music", false)) {
      spotify_ = p.getBool("spotify", false);
      p.end();
    }
  }
  g.fillSprite(TFT_BLACK);
  g.setFont(&fonts::DejaVu18);
  g.setTextDatum(top_left);
  g.setTextColor(kWhite);
  if (!st.connected) {
    g.drawString("Not connected", kX, 10);
    g.setFont(&fonts::DejaVu12);
    g.setTextColor(kGrey);
    g.drawString("Run on your Mac: deck run", kX, 40);
    return;
  }
  g.drawString(spotify_ ? "Spotify" : "Apple Music", kX, 10);
  for (int i = 0; i < 2; i++)
    g.fillCircle(kRight - 4 - (1 - i) * 12, 19, 3, i == (int)spotify_ ? kWhite : kTrack);

  const Player& p = spotify_ ? st.spotify : st.appleMusic;
  const char* other = spotify_ ? "Tap for Apple Music" : "Tap for Spotify";
  switch (p.state) {
    case Play::Playing:
    case Play::Paused:  drawTrack(g, p, now - st.receivedMs); break;
    case Play::Blocked: message(g, "Waiting for access", "Allow it on your Mac, in System Settings:",
                                "Privacy & Security, Automation"); break;
    case Play::Closed:  message(g, "Not open", other); break;
    case Play::Stopped: message(g, "Nothing playing", other); break;
    default:            message(g, "No data yet", "Is the bridge up to date?"); break;
  }
}

void MusicWidget::drawTrack(M5Canvas& g, const Player& p, uint32_t age) {
  const char* title = p.title[0] ? p.title : "Unknown track";
  g.setTextColor(kWhite);
  setFontFor(g, kLarge, title);
  int y = 56 + 30 * drawTitle(g, title, 56, 30) + 6;
  setFontFor(g, kSmall, p.artist);
  g.setTextColor(kWhite);
  fitText(g, p.artist, kX, y, kW);
  if (p.artist[0]) y += 22;
  setFontFor(g, kSmall, p.album);
  g.setTextColor(kGrey);
  fitText(g, p.album, kX, y, kW);

  const bool playing = p.state == Play::Playing;
  int32_t at = p.position + (playing ? (int32_t)age : 0);
  if (p.duration) at = min(at, p.duration);
  g.fillRoundRect(kX, 188, kW, 8, 4, kTrack);
  if (p.duration)
    g.fillRoundRect(kX, 188, max(8, (int)((int64_t)kW * at / p.duration)), 8, 4, playing ? kWhite : kGrey);
  char v[16];
  g.setFont(&fonts::DejaVu12);
  g.setTextColor(kGrey);
  formatTime(v, sizeof v, at);
  g.drawString(v, kX, 206);
  g.setTextDatum(top_center);
  g.setTextColor(playing ? kWhite : kGrey);
  g.drawString(playing ? "Playing" : "Paused", kScreenW / 2, 206);
  if (p.duration) {
    formatTime(v, sizeof v, p.duration);
    g.setTextDatum(top_right);
    g.setTextColor(kGrey);
    g.drawString(v, kRight, 206);
  }
}
