#pragma once
#include <M5Unified.h>
#include "AgentState.h"

// Pixel-art Claude Code character. (cx, baseY) is the point between its feet.
void drawMascot(M5Canvas& g, int cx, int baseY, Status status, uint32_t now, uint32_t bg,
                bool hello = false);
