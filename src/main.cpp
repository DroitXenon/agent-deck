#include <M5Unified.h>
#include "AgentState.h"
#include "Demo.h"
#include "Link.h"
#include "PageManager.h"
#include "pages/MainPage.h"

static AgentState state;
static Link link_;
static PageManager pages;
static MainPage mainPage;

void setup() {
  link_.begin();
  auto cfg = M5.config();
  cfg.serial_baudrate = 0;  // Link owns the port
  M5.begin(cfg);
  M5.Display.setRotation(0);  // the CoreS3 panel is 320x240 landscape at rotation 0
  M5.Display.setBrightness(140);
  M5.Display.fillScreen(TFT_BLACK);

  pages.add(&mainPage);  // new pages are registered here
  pages.begin();
}

void loop() {
  M5.update();
#ifdef DEMO
  demoLoop(state, pages);
#else
  link_.loop(state);
#endif
  pages.loop(state);
  delay(2);
}
