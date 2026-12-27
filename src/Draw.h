#pragma once
#include <M5Unified.h>

// Helpers shared by the widgets.
void formatDuration(char* out, size_t n, int32_t seconds);  // "1h 08m"
void formatTokens(char* out, size_t n, uint64_t tokens);    // "12.3M"

// Draws text, shortened with ".." when it is wider than maxW.
void fitText(M5Canvas& g, const char* text, int x, int y, int maxW);
