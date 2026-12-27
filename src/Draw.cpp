#include "Draw.h"

void formatDuration(char* out, size_t n, int32_t s) {
  if (s < 60) snprintf(out, n, "%ds", (int)s);
  else if (s < 3600) snprintf(out, n, "%dm %02ds", (int)(s / 60), (int)(s % 60));
  else if (s < 86400) snprintf(out, n, "%dh %02dm", (int)(s / 3600), (int)(s % 3600 / 60));
  else snprintf(out, n, "%dd %dh", (int)(s / 86400), (int)(s % 86400 / 3600));
}

void formatTokens(char* out, size_t n, uint64_t t) {
  static const char units[] = {'K', 'M', 'B'};
  if (t < 1000) {
    snprintf(out, n, "%d", (int)t);
    return;
  }
  double v = t / 1000.0;
  int u = 0;
  while (v >= 999.5 && u < 2) { v /= 1000; u++; }
  snprintf(out, n, v < 99.95 ? "%.1f%c" : "%.0f%c", v, units[u]);
}

void fitText(M5Canvas& g, const char* text, int x, int y, int maxW) {
  char buf[100];
  strlcpy(buf, text, sizeof buf);
  int n = strlen(buf);
  if (g.textWidth(buf) > maxW) {
    while (n > 1) {
      do n--; while (n > 0 && (buf[n] & 0xC0) == 0x80);  // whole UTF-8 characters
      buf[n] = 0;
      char probe[104];
      snprintf(probe, sizeof probe, "%s..", buf);
      if (g.textWidth(probe) <= maxW) { strlcpy(buf, probe, sizeof buf); break; }
    }
  }
  g.drawString(buf, x, y);
}
