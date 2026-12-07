// Motor test: drives the TMC2209 directly with no libraries, to check the wiring and the driver.
//
// What it does, over and over:
//   1. SLOW: 10 single steps, one every half second. Watch the driver's yellow "S" LED blink with each step.
//   2. FAST: 3 seconds of continuous stepping. The gearbox output shaft should turn about 50 degrees.
//   3. Flips direction (the driver's green "F" / red "B" LEDs swap) and repeats.
//
// Pins (same as the main firmware): STEP = GPIO 18, DIR = GPIO 19, EN = GPIO 21.

#include <Arduino.h>

const int PIN_STEP = 18;
const int PIN_DIR = 19;
const int PIN_EN = 21;     // LOW = motor powered

bool dirHigh = true;

void stepOnce() {
  digitalWrite(PIN_STEP, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_STEP, LOW);
}

void setup() {
  Serial.begin(115200);
  delay(500);
  pinMode(PIN_STEP, OUTPUT);
  pinMode(PIN_DIR, OUTPUT);
  pinMode(PIN_EN, OUTPUT);
  digitalWrite(PIN_STEP, LOW);
  digitalWrite(PIN_EN, LOW);           // enable the driver
  Serial.println("\nMotor test (no libraries). STEP=18 DIR=19 EN=21");
  Serial.println("Make sure the 12 V supply is on.");
}

void loop() {
  digitalWrite(PIN_DIR, dirHigh ? HIGH : LOW);
  Serial.printf("\nDIR = %s  (driver LED: %s)\n", dirHigh ? "HIGH" : "LOW", dirHigh ? "red B" : "green F");

  Serial.println("SLOW: 10 steps, one every 0.5 s -> the yellow S LED should blink each time");
  for (int i = 0; i < 10; i++) {
    stepOnce();
    digitalWrite(PIN_STEP, HIGH);      // hold STEP high for 100 ms so the S LED blink is easy to see
    delay(100);
    digitalWrite(PIN_STEP, LOW);
    delay(400);
  }

  Serial.println("FAST: 3 s of stepping -> the output shaft should turn about 50 degrees");
  uint32_t t0 = millis();
  while (millis() - t0 < 3000) {
    stepOnce();
    delayMicroseconds(625);            // 1600 steps/s = one motor turn per second at 1/8 microstepping (18 deg/s at the output)
  }

  Serial.println("pause 2 s, then reverse");
  delay(2000);
  dirHigh = !dirHigh;
}
