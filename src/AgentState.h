#pragma once
#include <Arduino.h>

enum class Status : uint8_t { Idle, Thinking, Tool, Input, Done, Error, Asleep };

struct Session {
  char id[12] = "";
  char project[32] = "";
  char branch[32] = "";
  char model[24] = "";
  char tool[24] = "";
  Status status = Status::Idle;
  uint32_t startedMs = 0;  // millis() at the start of the turn
  int32_t elapsed = -1;    // seconds, frozen once the turn ends; -1 hides it
  bool running = false;
  int8_t context = -1;     // percent used, -1 unknown
  float cost = -1;         // USD, -1 unknown
};

struct Limit {
  int8_t used = -1;        // percent, -1 unknown
  int32_t resetsIn = -1;   // seconds at receivedMs
};

// Everything the pages may show. Only the data source writes to it.
struct AgentState {
  static constexpr int kMaxSessions = 6;
  Session sessions[kMaxSessions];
  int count = 0;
  Limit fiveHour, sevenDay;
  uint32_t receivedMs = 0;
  bool connected = false;
  uint32_t revision = 0;   // bumped on every change
};

const char* statusLabel(Status s);
Status parseStatus(const char* s);
