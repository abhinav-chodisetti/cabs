// ui.h: 16x2 LCD, start/stop buttons, status LED and the home switch input.
#pragma once
#include <Arduino.h>

#include "config.h"

class Button {
 public:
  void begin(uint8_t pin);
  bool pressed();          // true once per press (debounced falling edge)
 private:
  uint8_t pin_ = 0;
  bool stable_ = true;     // HIGH = released (INPUT_PULLUP)
  bool lastRead_ = true;
  uint32_t changedAt_ = 0;
};

enum class LedMode { Off, On, Blink, FastBlink };

class Ui {
 public:
  void begin();
  void update();                                      // call every loop: LED blinking, LCD refresh
  void show(const String& line1, const String& line2);  // only redraws when the text changes
  void led(LedMode m) { ledMode_ = m; }
  bool startPressed() { return HAVE_BUTTONS && start_.pressed(); }
  bool stopPressed() { return HAVE_BUTTONS && stop_.pressed(); }
  static bool homeSwitch();                           // true = lever at home (NC switch open)

 private:
  Button start_, stop_;
  String want1_, want2_, shown1_, shown2_;
  uint32_t lastLcd_ = 0;
  LedMode ledMode_ = LedMode::Off;
};
