#include "Settings.h"
#include <M5Unified.h>
#include <Preferences.h>

void Settings::load() {
  Preferences p;
  if (p.begin("deck", false)) {
    brightness = constrain(p.getInt("bright", brightness), 5, 100);
    volume = constrain(p.getInt("volume", volume), 0, 100);
    p.end();
  }
}

void Settings::save() const {
  Preferences p;
  if (p.begin("deck", false)) {
    p.putInt("bright", brightness);
    p.putInt("volume", volume);
    p.end();
  }
}

void Settings::apply() const {
  M5.Display.setBrightness(brightness * 255 / 100);
  M5.Speaker.setVolume(volume * 255 / 100);
}
