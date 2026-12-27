#include "Mascot.h"
#include "Theme.h"

namespace {
constexpr int U = 6;  // screen pixels per art pixel

// 5x5 bitmaps, one byte per row, leftmost pixel in bit 4.
const uint8_t kBang[5]  PROGMEM = {0b00100, 0b00100, 0b00100, 0b00000, 0b00100};
const uint8_t kCheck[5] PROGMEM = {0b00001, 0b00010, 0b10100, 0b01000, 0b00000};
const uint8_t kZ[5]     PROGMEM = {0b11111, 0b00010, 0b00100, 0b01000, 0b11111};

void bitmap(M5Canvas& g, const uint8_t* rows, int x, int y, int px, uint32_t color) {
  for (int r = 0; r < 5; r++)
    for (int c = 0; c < 5; c++)
      if (rows[r] & (0x10 >> c)) g.fillRect(x + c * px, y + r * px, px, px, color);
}
}  // namespace

void drawMascot(M5Canvas& g, int cx, int baseY, Status s, uint32_t now, uint32_t bg, bool hello) {
  const int step = (now / 150) % 4;
  const bool slow = (now / 700) % 2;
  uint32_t body = theme::kCoral;
  int dx = 0, lift = 0, squash = 0;      // art moves in screen pixels
  int armL = 0, armR = 0;                // art pixels, positive is up
  int legUp[4] = {0, 0, 0, 0};
  enum { Open, Shut, Happy, Cross } eyes = Open;
  int lookX = 0, lookY = 0;

  switch (s) {
    case Status::Idle:
      squash = slow ? 2 : 0;
      if (now % 3600 < 160) eyes = Shut;
      break;
    case Status::Thinking:
      squash = slow ? 2 : 0;
      lookY = -4;
      lookX = (now / 1400) % 2 ? 4 : -4;
      if (now % 2900 < 140) eyes = Shut;
      break;
    case Status::Tool:
      lift = step % 2 ? 3 : 0;
      legUp[0] = legUp[2] = step < 2 ? 1 : 0;
      legUp[1] = legUp[3] = step < 2 ? 0 : 1;
      armL = step < 2 ? 1 : -1;
      armR = -armL;
      lookY = 3;
      break;
    case Status::Input: {
      const int hop[8] = {0, 8, 13, 15, 13, 8, 0, 0};
      lift = hop[(now / 70) % 8];
      armR = step % 2 ? 3 : 2;
      armL = lift ? 1 : 0;
      break;
    }
    case Status::Done:
      eyes = Happy;
      lift = slow ? 4 : 0;
      armL = armR = 2;
      break;
    case Status::Error:
      eyes = Cross;
      body = 0xA8604C;
      dx = now % 2000 < 400 ? (step % 2 ? 3 : -3) : 0;
      armL = armR = -1;
      break;
    case Status::Asleep:
      eyes = Shut;
      body = 0x7A4A3A;
      squash = (now / 1500) % 2 ? 8 : 5;
      armL = armR = -2;
      break;
  }

  if (hello) {  // answers a tap: a happy hop with a wave
    const int hop[6] = {0, 7, 11, 11, 7, 0};
    eyes = Happy;
    squash = lookX = lookY = 0;
    lift = hop[(now / 70) % 6];
    armL = 1;
    armR = step % 2 ? 3 : 2;
    for (int& l : legUp) l = 0;
  }

  // Shadow stays on the ground and shrinks as the body rises.
  const int sw = 6 * U - lift;
  g.fillRect(cx - sw, baseY + 2, sw * 2, 3, theme::kTrack);

  const int left = cx - 6 * U + dx;
  const int legH = 2 * U;
  const int top = baseY - legH - 7 * U - lift + squash;
  const int bottom = baseY - legH - lift;

  const int legCol[4] = {1, 3, 8, 10};
  for (int i = 0; i < 4; i++)
    g.fillRect(left + legCol[i] * U, bottom - 1, U, legH + 1 - legUp[i] * U, body);
  g.fillRect(left, top, 12 * U, bottom - top, body);
  g.fillRect(left - 2 * U, top + (3 - armL) * U, 2 * U, 2 * U, body);
  g.fillRect(left + 12 * U, top + (3 - armR) * U, 2 * U, 2 * U, body);

  for (int i = 0; i < 2; i++) {
    const int ex = left + (i ? 9 : 2) * U + lookX, ey = top + 2 * U + lookY;
    switch (eyes) {
      case Open:  g.fillRect(ex, ey, U, 2 * U, bg); break;
      case Shut:  g.fillRect(ex - 2, ey + U, U + 4, 3, bg); break;
      case Happy:
        g.fillRect(ex + 1, ey, 4, 4, bg);
        g.fillRect(ex - 3, ey + 4, 4, 4, bg);
        g.fillRect(ex + 5, ey + 4, 4, 4, bg);
        break;
      case Cross:
        for (int k = 0; k < 4; k++) {
          g.fillRect(ex - 3 + k * 3, ey + k * 3, 3, 3, bg);
          g.fillRect(ex + 6 - k * 3, ey + k * 3, 3, 3, bg);
        }
        break;
    }
  }

  // Extras above the head, at a height that does not move with the body.
  const int hy = baseY - legH - 7 * U - 42;
  switch (s) {
    case Status::Thinking:
      for (int i = 0; i < 3; i++) {
        bool on = (int)((now / 350) % 4) > i;
        g.fillRect(cx - 20 + i * 16, hy + 14, 8, 8, on ? theme::kText : theme::kTrack);
      }
      break;
    case Status::Tool:
      for (int i = 0; i < 3; i++) {
        int t = (now / 40 + i * 9) % 27;
        g.fillRect(cx - 32 + i * 30, hy + 28 - t, 4, 4, t < 20 ? theme::kBlue : theme::kTrack);
      }
      break;
    case Status::Input: bitmap(g, kBang, cx - 12, hy - 8, 5, theme::kAmber); break;
    case Status::Done:  bitmap(g, kCheck, cx - 12, hy, 5, theme::kGreen); break;
    case Status::Asleep:
      for (int i = 0; i < 2; i++) {
        int t = (now / 60 + i * 25) % 50;
        bitmap(g, kZ, cx + 8 + t / 3, hy + 40 - t, i ? 2 : 3, theme::kDim);
      }
      break;
    default: break;
  }
}
