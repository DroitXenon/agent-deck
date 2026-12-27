#include "Demo.h"
#include "Theme.h"

namespace {
int held = -1;

struct FakeTouch {
  bool active = false;
  int x0, y0, x1, y1;
  uint32_t start, ms;
} fake;

// The USB driver can hold back the end of a reply until more is written.
void pad() {
  for (int i = 0; i < 4; i++) {
    for (int k = 0; k < 64; k++) Serial.write('\n');
    delay(2);
  }
}

void command(const char* line, Shell& shell) {
  if (line[0] != '!') return;
  const char c = line[1];
  if (c >= '0' && c <= '6') held = c - '0';
  if (c == 'a') held = -1;
  if (c == 'f') {
    Serial.printf("FRAME %u ms, drawing %u ms, free memory %u\n", (unsigned)shell.frameTime(),
                  (unsigned)shell.drawTime(), (unsigned)ESP.getFreeHeap());
    pad();
  }
  if (c == 's') {
    Serial.setTxTimeoutMs(1000);
    Serial.printf("SHOT %d %d\n", (int)M5.Display.width(), (int)M5.Display.height());
    shell.screenshot(Serial);
    pad();
    Serial.setTxTimeoutMs(0);
  }
  if (c == 't') {
    unsigned ms;
    if (sscanf(line + 2, "%d %d %d %d %u", &fake.x0, &fake.y0, &fake.x1, &fake.y1, &ms) == 5) {
      fake.ms = max(1u, ms);
      fake.start = millis();
      fake.active = true;
    }
  }
}

class Placeholder : public Widget {
  const char* name() const override { return "Demo"; }
  void draw(M5Canvas& g, const AgentState&, uint32_t) override {
    g.fillSprite(TFT_BLACK);
    g.setTextDatum(middle_center);
    g.setTextColor(theme::kText);
    g.setFont(&fonts::DejaVu18);
    g.drawString("Second widget", kScreenW / 2, kScreenH / 2);
  }
} placeholder;
}  // namespace

Widget* demoWidget() { return &placeholder; }

void demoLoop(AgentState& st, Shell& shell) {
  static char line[64];
  static size_t len = 0;
  while (Serial.available()) {
    const char c = Serial.read();
    if (c == '\n') {
      line[len] = 0;
      command(line, shell);
      len = 0;
    } else if (len < sizeof line - 1) {
      line[len++] = c;
    }
  }
  if (fake.active) {
    const float f = min(1.0f, (millis() - fake.start) / (float)fake.ms);
    const int x = fake.x0 + (fake.x1 - fake.x0) * f, y = fake.y0 + (fake.y1 - fake.y0) * f;
    static bool last = false;
    if (f < 1) shell.fakeTouch(true, x, y);
    else if (!last) { shell.fakeTouch(true, x, y); last = true; }
    else { shell.fakeTouch(false, x, y); last = false; fake.active = false; }
  } else {
    shell.releaseFake();
  }

  static int phase = -1;
  static const Status order[] = {Status::Idle, Status::Thinking, Status::Tool, Status::Input,
                                 Status::Done, Status::Error,    Status::Asleep};
  const uint32_t now = millis();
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
