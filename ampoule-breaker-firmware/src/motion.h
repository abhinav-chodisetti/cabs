// motion.h: the stepper, its TMC2209 driver and homing, in lever degrees.
// Positive angles swing the lever from home toward the ampoule.
#pragma once
#include <Arduino.h>

class Motion {
 public:
  enum class HomeResult { Running, Done, Failed };

  void begin();
  bool driverOk() const { return tmcOk_; }    // UART answered at startup
  void enable(bool on);
  bool enabled() const { return enabled_; }

  float angle() const;                         // degrees from home
  bool moving() const;
  void moveTo(float deg, float degPerSec);     // non-blocking
  void runForward(float degPerSec);            // keep moving toward the ampoule until stopped
  void stopNow();                              // immediate stop, no deceleration (fracture, stop button)
  void setAngle(float deg);                    // redefine the current position

  void startHoming();
  HomeResult updateHoming(bool switchPressed); // call every loop until it returns Done or Failed
  bool homed() const { return homed_; }

  String driverStatus();                       // human-readable TMC2209 flags for the 'i' command

 private:
  enum class HomeStep { Clear, Search, Backoff, BackoffWait, Touch, Zero, Park };
  HomeStep step_ = HomeStep::Clear;
  bool homed_ = false;
  bool tmcOk_ = false;
  bool enabled_ = false;
  long searchStart_ = 0;
  int pressedCount_ = 0;
};
