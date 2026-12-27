#include "AgentState.h"

static const struct { const char* key; const char* label; } kNames[] = {
    {"idle", "Idle"},         {"thinking", "Thinking"}, {"tool", "Working"},
    {"input", "Your turn"},   {"done", "Done"},         {"error", "Error"},
    {"asleep", "Asleep"},
};

const char* statusLabel(Status s) { return kNames[(int)s].label; }

Status parseStatus(const char* s) {
  for (int i = 0; i < 7; i++)
    if (s && !strcmp(s, kNames[i].key)) return (Status)i;
  return Status::Idle;
}
