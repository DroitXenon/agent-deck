#include "Demo.h"

void demoLoop(AgentState& st, PageManager& pages) {
  static int phase = -1, held = -1;
  static const Status order[] = {Status::Idle, Status::Thinking, Status::Tool, Status::Input,
                                 Status::Done, Status::Error,    Status::Asleep};
  const uint32_t now = millis();
  const int c = Serial.read();
  if (c >= '0' && c <= '6') held = c - '0';
  if (c == 'a') held = -1;
  if (c == 's') {
    Serial.setTxTimeoutMs(1000);
    Serial.printf("SHOT %d %d\n", (int)M5.Display.width(), (int)M5.Display.height());
    pages.screenshot(Serial);
    Serial.setTxTimeoutMs(0);
  }
  const int p = held >= 0 ? held : (now / 6000) % 7;
  if (p == phase) return;
  phase = p;
  const Status s = order[p];

  st.connected = s != Status::Asleep;
  st.count = 2;
  Session& a = st.sessions[0];
  strlcpy(a.id, "demo-a", sizeof a.id);
  strlcpy(a.project, "agent-deck", sizeof a.project);
  strlcpy(a.branch, "page/main", sizeof a.branch);
  strlcpy(a.model, "Opus 5.6", sizeof a.model);
  strlcpy(a.tool, s == Status::Tool || s == Status::Input ? "Bash" : "", sizeof a.tool);
  a.status = s;
  a.running = s == Status::Thinking || s == Status::Tool;
  a.elapsed = s == Status::Idle ? -1 : 83;
  a.startedMs = now - 83000;
  a.context = 42;
  a.cost = 1.27f;

  Session& b = st.sessions[1];
  strlcpy(b.id, "demo-b", sizeof b.id);
  strlcpy(b.project, "a-project-with-a-long-name", sizeof b.project);
  strlcpy(b.branch, "feature/some-long-branch", sizeof b.branch);
  strlcpy(b.model, "Sonnet 5.6", sizeof b.model);
  b.status = Status::Idle;
  b.context = 91;
  b.cost = 12.5f;

  st.fiveHour.used = 50;
  st.fiveHour.resetsIn = 4100;
  st.sevenDay.used = 76;
  st.sevenDay.resetsIn = 400000;
  st.receivedMs = now;
  st.revision++;
}
