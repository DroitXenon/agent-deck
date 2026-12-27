#include "Link.h"
#include <ArduinoJson.h>

void Link::begin() {
  Serial.setRxBufferSize(8192);
  Serial.setTxTimeoutMs(0);  // never stall the display when nobody is reading
  Serial.begin(115200);
}

void Link::loop(AgentState& st) {
  while (Serial.available()) {
    int c = Serial.read();
    if (c < 0) break;
    if (c == '\n') {
      if (!overflow_ && len_) { line_[len_] = 0; apply(st); }
      len_ = 0;
      overflow_ = false;
    } else if (len_ < kMaxLine - 1) {
      line_[len_++] = (char)c;
    } else {
      overflow_ = true;
    }
  }
  if (st.connected && millis() - st.receivedMs > kTimeoutMs) {
    st.connected = false;
    st.revision++;
  }
}

static void readLimit(JsonVariantConst j, Limit& l) {
  l.used = constrain(j["used"] | -1, -1, 100);
  l.resetsIn = j["resets_in"] | -1;
}

static void readPeriod(JsonVariantConst j, Period& p) {
  p = Period();
  for (int i = 0; i < 4; i++) p.tokens[i] = j["tokens"][i].as<uint64_t>();
  for (JsonVariantConst m : j["models"].as<JsonArrayConst>()) {
    if (p.modelCount == Period::kMaxModels) break;
    ModelUse& use = p.models[p.modelCount++];
    strlcpy(use.name, m[0] | "", sizeof use.name);
    use.tokens = m[1].as<uint64_t>();
  }
  p.peak = j["peak"].as<uint64_t>();
  for (int i = 0; i < Period::kMaxBars; i++) p.bars[i] = constrain(j["bars"][i] | 0, 0, 100);
}

static void readUsage(JsonVariantConst j, Usage& u) {
  u.known = !j.isNull();
  if (!u.known) return;
  u.hour = constrain(j["hour"] | 0, 0, 23);
  u.weekday = constrain(j["weekday"] | 0, 0, 6);
  readPeriod(j["today"], u.today);
  readPeriod(j["week"], u.week);
}

static void readGitHub(JsonVariantConst j, GitHub& h) {
  h = GitHub();
  strlcpy(h.error, j["error"] | "", sizeof h.error);
  h.known = !j["login"].isNull();
  if (!h.known) return;
  strlcpy(h.login, j["login"] | "", sizeof h.login);
  strlcpy(h.days, j["days"] | "", sizeof h.days);
  for (JsonVariantConst m : j["months"].as<JsonArrayConst>()) {
    if (h.monthCount == GitHub::kMaxMonths) break;
    MonthLabel& label = h.months[h.monthCount++];
    label.week = constrain(m[0] | 0, 0, GitHub::kMaxWeeks - 1);
    label.month = constrain(m[1] | 1, 1, 12);
  }
  for (JsonVariantConst n : j["recent"].as<JsonArrayConst>()) {
    if (h.recentCount == GitHub::kRecent) break;
    h.recent[h.recentCount++] = n | 0;
  }
  for (JsonVariantConst l : j["languages"].as<JsonArrayConst>()) {
    if (h.languageCount == GitHub::kMaxLanguages) break;
    Language& language = h.languages[h.languageCount++];
    strlcpy(language.name, l[0] | "", sizeof language.name);
    language.repos = l[1] | 0;
  }
  h.total = j["total"] | 0;
  h.streak = j["streak"] | 0;
  h.longest = j["longest"] | 0;
  h.best = j["best"] | 0;
  h.commits = j["commits"] | 0;
  h.prs = j["prs"] | 0;
  h.reviews = j["reviews"] | 0;
  h.issues = j["issues"] | 0;
  h.followers = j["followers"] | 0;
  h.repos = j["repos"] | 0;
  h.stars = j["stars"] | 0;
  h.openPrs = j["open_prs"] | 0;
  h.toReview = j["to_review"] | 0;
  h.since = j["since"] | 0;
}

static void readPlayer(JsonVariantConst j, Player& p) {
  static const char* const names[] = {"", "closed", "blocked", "stopped", "paused", "playing"};
  p = Player();
  const char* state = j["state"] | "";
  for (int i = 1; i < 6; i++)
    if (!strcmp(state, names[i])) p.state = (Play)i;
  strlcpy(p.title, j["title"] | "", sizeof p.title);
  strlcpy(p.artist, j["artist"] | "", sizeof p.artist);
  strlcpy(p.album, j["album"] | "", sizeof p.album);
  p.position = max<int32_t>(0, j["position"] | 0);
  p.duration = max<int32_t>(0, j["duration"] | 0);
}

void Link::apply(AgentState& st) {
  JsonDocument doc;
  if (deserializeJson(doc, line_) || doc["v"].as<int>() != 1) return;
  const uint32_t now = millis();
  int n = 0;
  for (JsonVariantConst j : doc["sessions"].as<JsonArrayConst>()) {
    if (n == AgentState::kMaxSessions) break;
    Session s;
    strlcpy(s.id, j["id"] | "", sizeof s.id);
    strlcpy(s.project, j["project"] | "", sizeof s.project);
    strlcpy(s.branch, j["branch"] | "", sizeof s.branch);
    strlcpy(s.model, j["model"] | "", sizeof s.model);
    strlcpy(s.tool, j["tool"] | "", sizeof s.tool);
    s.status = parseStatus(j["status"] | "idle");
    s.elapsed = j["elapsed"] | -1;
    s.running = (j["running"] | false) && s.elapsed >= 0;
    s.startedMs = now - (uint32_t)max<int32_t>(0, s.elapsed) * 1000;
    s.context = constrain(j["context"] | -1, -1, 100);
    s.cost = j["cost"] | -1.0f;
    st.sessions[n++] = s;
  }
  st.count = n;
  readLimit(doc["five_hour"], st.fiveHour);
  readLimit(doc["seven_day"], st.sevenDay);
  readUsage(doc["usage"], st.usage);
  readGitHub(doc["github"], st.github);
  readPlayer(doc["music"]["apple"], st.appleMusic);
  readPlayer(doc["music"]["spotify"], st.spotify);
  st.receivedMs = now;
  st.connected = true;
  st.revision++;
  Serial.println("{\"ok\":true}");
}
