#pragma once
#include <Arduino.h>

// Device settings, kept across restarts. Values are percentages.
struct Settings {
  int brightness = 55;
  int volume = 0;  // 0 is silent
  void load();
  void save() const;
  void apply() const;
};
