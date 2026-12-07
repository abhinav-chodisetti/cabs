#include "loadcell.h"

#include <HX711.h>
#include <Preferences.h>

#include "config.h"

namespace {
HX711 hx;
Preferences prefs;
constexpr float G = 9.80665f;
}  // namespace

void LoadCell::begin() {
  hx.begin(PIN_HX_DT, PIN_HX_SCK);
  // The same storage the load cell test program used, so a calibration done there carries over.
  prefs.begin("loadcell", false);
  countsPerNewton_ = prefs.getFloat("cpn", 0.0f);
  sign_ = prefs.getFloat("sign", 1.0f);
  rateWindowStart_ = millis();
}

bool LoadCell::update() {
  if (!hx.is_ready()) return false;
  raw_ = hx.read() - zero_;
  force_ = calibrated() ? sign_ * raw_ / countsPerNewton_ : 0.0f;
  lastSampleMs_ = millis();
  rateCount_++;
  if (lastSampleMs_ - rateWindowStart_ >= 2000) {
    rate_ = rateCount_ * 1000.0f / (lastSampleMs_ - rateWindowStart_);
    rateCount_ = 0;
    rateWindowStart_ = lastSampleMs_;
  }
  return true;
}

long LoadCell::readAverage(int n) {
  long long sum = 0;
  for (int i = 0; i < n; i++) {
    uint32_t t0 = millis();
    while (!hx.is_ready()) {
      if (millis() - t0 > 500) return 0;   // HX711 not answering: leave the zero unchanged
      delay(1);
    }
    sum += hx.read();
  }
  return static_cast<long>(sum / n);
}

void LoadCell::tare() {
  long z = readAverage(TARE_SAMPLES);
  if (z != 0) zero_ = z;
}

bool LoadCell::calibrate(float grams) {
  if (grams <= 0) return false;
  long counts = readAverage(TARE_SAMPLES) - zero_;
  if (counts == 0) return false;
  countsPerNewton_ = counts / (grams / 1000.0f * G);
  sign_ = 1.0f;                       // the hanging mass defines "positive"; flip later if needed
  prefs.putFloat("cpn", countsPerNewton_);
  prefs.putFloat("sign", sign_);
  return true;
}

void LoadCell::flipSign() {
  sign_ = -sign_;
  prefs.putFloat("sign", sign_);
}
