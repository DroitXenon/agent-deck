#include "Demo.h"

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

void fill(Period& p, uint64_t scale, int bars, int current) {
  static const uint8_t heights[] = {30, 0, 55, 80, 100, 45, 62};
  p = Period();
  const uint64_t tokens[] = {scale / 90, scale / 60, scale / 14, scale};
  uint64_t total = 0;
  for (int i = 0; i < 4; i++) total += p.tokens[i] = tokens[i];
  static const char* const names[] = {"Opus 5.6", "Sonnet 5.6", "Other"};
  const int share[] = {72, 23, 5};
  p.modelCount = 3;
  for (int i = 0; i < 3; i++) {
    strlcpy(p.models[i].name, names[i], sizeof p.models[i].name);
    p.models[i].tokens = total * share[i] / 100;
  }
  p.peak = total / 4;
  for (int i = 0; i < bars; i++) p.bars[i] = i > current || (bars == 24 && i < 8) ? 0 : heights[i % 7];
}

void fill(GitHub& h) {
  h = GitHub();
  h.known = true;
  strlcpy(h.login, "octocat", sizeof h.login);
  const int days = 52 * 7 + 4;  // today is a Wednesday
  for (int i = 0; i < days; i++) {
    const int n = (i * 7919 + i * i * 31) % 97;  // looks random, always the same
    h.days[i] = n < 35 ? '0' : n < 60 ? '1' : n < 78 ? '2' : n < 90 ? '3' : '4';
  }
  for (int i = 0; i < 12; i++) {
    MonthLabel& label = h.months[h.monthCount++];
    label.week = i * 13 / 3;
    label.month = i + 1;
  }
  for (int i = 0; i < GitHub::kRecent; i++)
    h.recent[h.recentCount++] = (h.days[days - GitHub::kRecent + i] - '0') * 6;
  h.total = 1482; h.streak = 12; h.longest = 41; h.best = 57;
  h.commits = 1103; h.prs = 214; h.reviews = 96; h.issues = 38;
  h.followers = 128; h.repos = 42; h.stars = 317; h.openPrs = 4; h.toReview = 2; h.since = 2011;
  static const char* const names[] = {"TypeScript", "Python", "Jupyter Notebook", "C++", "Swift"};
  const int repos[] = {14, 11, 6, 3, 1};
  for (int i = 0; i < 5; i++) {
    strlcpy(h.languages[i].name, names[i], sizeof h.languages[i].name);
    h.languages[i].repos = repos[i];
  }
  h.languageCount = 5;
}

void play(Player& p, Play state, const char* title, const char* artist, const char* album) {
  p.state = state;
  strlcpy(p.title, title, sizeof p.title);
  strlcpy(p.artist, artist, sizeof p.artist);
  strlcpy(p.album, album, sizeof p.album);
  p.position = 83000;
  p.duration = 225000;
}
}  // namespace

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
  st.usage.known = true;
  st.usage.hour = 15;
  st.usage.weekday = 2;
  fill(st.usage.today, 128000000, 24, 15);
  fill(st.usage.week, 2450000000, 7, 6);
  fill(st.github);
  play(st.appleMusic, Play::Playing, "A Song With Quite a Long Name (Live at the Harbour)", "The Example Band",
       "Made-up Album");
  play(st.spotify, Play::Paused, "\u6708\u4eae\u4e0e\u6d77", "Caf\u00e9 \u30c6\u30b9\u30c8", "\ub178\ub798");
  st.receivedMs = now;
  st.revision++;
}
