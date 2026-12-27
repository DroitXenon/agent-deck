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

struct ModelUse {
  char name[24] = "";
  uint64_t tokens = 0;
};

// Tokens used in one stretch of time.
struct Period {
  static constexpr int kMaxModels = 3, kMaxBars = 24;
  uint64_t tokens[4] = {};       // input, output, cache write, cache read
  ModelUse models[kMaxModels];   // most used first
  int modelCount = 0;
  uint64_t peak = 0;             // tokens in the highest bar
  uint8_t bars[kMaxBars] = {};   // percent of the peak
};

struct Usage {
  bool known = false;
  uint8_t hour = 0, weekday = 0;  // on the Mac; Monday is 0
  Period today;                   // one bar per hour
  Period week;                    // one bar per day, today last
};

// Everything the pages may show. Only the data source writes to it.
struct AgentState {
  static constexpr int kMaxSessions = 6;
  Session sessions[kMaxSessions];
  int count = 0;
  Limit fiveHour, sevenDay;
  Usage usage;
  uint32_t receivedMs = 0;
  bool connected = false;
  uint32_t revision = 0;   // bumped on every change
};

const char* statusLabel(Status s);
Status parseStatus(const char* s);
