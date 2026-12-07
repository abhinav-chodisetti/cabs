#include "ui.h"

#include <LiquidCrystal.h>

#include "config.h"

namespace {
LiquidCrystal lcd(PIN_LCD_RS, PIN_LCD_E, PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);

String fit16(const String& s) {
  String t = s.substring(0, 16);
  while (t.length() < 16) t += ' ';
  return t;
}
}  // namespace

void Button::begin(uint8_t pin) {
  pin_ = pin;
  pinMode(pin_, INPUT_PULLUP);
}

bool Button::pressed() {
  bool r = digitalRead(pin_);
  uint32_t now = millis();
  if (r != lastRead_) {
    lastRead_ = r;
    changedAt_ = now;
  }
  if (now - changedAt_ >= DEBOUNCE_MS && r != stable_) {
    stable_ = r;
    return stable_ == LOW;        // pressed = pulled to GND
  }
  return false;
}

void Ui::begin() {
  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_HOME, INPUT_PULLUP);
  if (HAVE_BUTTONS) {
    start_.begin(PIN_START);
    stop_.begin(PIN_STOP);
  }
  if (HAVE_LCD) {
    lcd.begin(16, 2);
    lcd.clear();
  }
}

bool Ui::homeSwitch() { return digitalRead(PIN_HOME) == HIGH; }

void Ui::show(const String& line1, const String& line2) {
  want1_ = fit16(line1);
  want2_ = fit16(line2);
}

void Ui::update() {
  uint32_t now = millis();
  bool on = false;
  switch (ledMode_) {
    case LedMode::Off: on = false; break;
    case LedMode::On: on = true; break;
    case LedMode::Blink: on = (now / 250) % 2; break;
    case LedMode::FastBlink: on = (now / 80) % 2; break;
  }
  digitalWrite(PIN_LED, on ? HIGH : LOW);

  if (!HAVE_LCD || now - lastLcd_ < LCD_REFRESH_MS) return;
  lastLcd_ = now;
  if (want1_ != shown1_) {
    lcd.setCursor(0, 0);
    lcd.print(want1_);
    shown1_ = want1_;
  }
  if (want2_ != shown2_) {
    lcd.setCursor(0, 1);
    lcd.print(want2_);
    shown2_ = want2_;
  }
}
