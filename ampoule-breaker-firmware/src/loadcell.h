// loadcell.h: the load cell and HX711, read without blocking, in newtons.
#pragma once
#include <Arduino.h>

class LoadCell {
 public:
  void begin();
  // Call every loop. Returns true when a new sample arrived (the HX711 gives 10 or 80 a second).
  bool update();
  float force() const { return force_; }        // newtons, positive = the nose pressing on the glass
  long raw() const { return raw_; }             // counts, after tare
  bool calibrated() const { return countsPerNewton_ != 0.0f; }
  uint32_t lastSampleMs() const { return lastSampleMs_; }
  float samplesPerSecond() const { return rate_; }

  void tare();                                  // blocking: averages TARE_SAMPLES readings (~0.2 s at 80 Hz)
  bool calibrate(float grams);                  // blocking: known mass hanging on the nose, after a tare
  void flipSign();                              // if pressing the nose reads negative
  float countsPerNewton() const { return countsPerNewton_; }

 private:
  long readAverage(int n);
  long zero_ = 0;
  long raw_ = 0;
  float force_ = 0;
  float countsPerNewton_ = 0;
  float sign_ = 1.0f;
  uint32_t lastSampleMs_ = 0;
  uint32_t rateWindowStart_ = 0;
  uint32_t rateCount_ = 0;
  float rate_ = 0;
};
