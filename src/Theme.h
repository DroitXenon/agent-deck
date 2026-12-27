#pragma once
#include <M5Unified.h>
#include "AgentState.h"

namespace theme {
constexpr uint32_t kBg = 0x000000, kText = 0xF4F1EA, kDim = 0x9A948A,
                   kTrack = 0x37332F, kCoral = 0xD97757, kAmber = 0xF2B233, kGreen = 0x6CBF7B,
                   kRed = 0xE5534B, kBlue = 0x6FA8DC;

inline uint32_t statusColor(Status s) {
  switch (s) {
    case Status::Thinking: return kCoral;
    case Status::Tool:     return kBlue;
    case Status::Input:    return kAmber;
    case Status::Done:     return kGreen;
    case Status::Error:    return kRed;
    default:               return kDim;
  }
}
}  // namespace theme
