#include <M5Unified.h>
#include "AgentState.h"
#include "Demo.h"
#include "Link.h"
#include "Shell.h"
#include "widgets/GitHubWidget.h"
#include "widgets/MusicWidget.h"
#include "widgets/SessionWidget.h"
#include "widgets/UsageWidget.h"

static AgentState state;
static Link link_;
static Shell shell;
static SessionWidget sessionWidget;
static UsageWidget usageWidget;
static GitHubWidget githubWidget;
static MusicWidget musicWidget;

void setup() {
  link_.begin();
  auto cfg = M5.config();
  cfg.serial_baudrate = 0;  // Link owns the port
  M5.begin(cfg);
  M5.Display.setRotation(0);  // the CoreS3 panel is 320x240 landscape at rotation 0
  M5.Display.fillScreen(TFT_BLACK);

  shell.add(&sessionWidget);  // first: the shell assumes this one shows alerts
  shell.add(&usageWidget);
  shell.add(&githubWidget);
  shell.add(&musicWidget);
  shell.begin();
}

void loop() {
  M5.update();
#ifdef DEMO
  demoLoop(state, shell);
#else
  link_.loop(state);
#endif
  shell.loop(state);
  delay(1);
}
