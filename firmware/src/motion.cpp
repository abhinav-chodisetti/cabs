#include "motion.h"

#include <FastAccelStepper.h>
#include <TMCStepper.h>

#include "config.h"

namespace {
FastAccelStepperEngine engine;
FastAccelStepper* stepper = nullptr;
TMC2209Stepper driver(&Serial2, TMC_R_SENSE, TMC_ADDRESS);

long toSteps(float deg) { return lroundf(deg * STEPS_PER_DEG); }
uint32_t toHz(float degPerSec) { return static_cast<uint32_t>(max(1.0f, degPerSec * STEPS_PER_DEG)); }
}  // namespace

void Motion::begin() {
  // Driver settings over UART. If the driver doesn't answer, it still runs on its own defaults
  // (1/8 microstepping with MS1/MS2 open, current from its potentiometer).
  Serial2.begin(115200, SERIAL_8N1, PIN_TMC_RX, PIN_TMC_TX);
  driver.begin();
  tmcOk_ = driver.test_connection() == 0;
  if (tmcOk_) {
    driver.toff(4);                       // enable the driver stage
    driver.pdn_disable(true);             // PDN/UART pin is used for UART
    driver.mstep_reg_select(true);        // microsteps from the register, not MS1/MS2
    driver.I_scale_analog(false);         // current from the register, not the potentiometer
    driver.microsteps(MICROSTEPS);
    driver.rms_current(MOTOR_RMS_mA, HOLD_FRACTION);
    driver.en_spreadCycle(false);         // StealthChop: quiet at the slow feed
    driver.pwm_autoscale(true);
  }

  engine.init();
  stepper = engine.stepperConnectToPin(PIN_STEP);
  if (stepper) {
    stepper->setDirectionPin(PIN_DIR, !INVERT_DIR);
    stepper->setEnablePin(PIN_EN, true);  // EN is active low
    stepper->setAutoEnable(false);
    stepper->setAcceleration(static_cast<int32_t>(ACCEL_DEG_S2 * STEPS_PER_DEG));
  }
  enable(true);
}

void Motion::enable(bool on) {
  if (!stepper) return;
  if (on) stepper->enableOutputs();
  else {
    stepper->forceStop();
    stepper->disableOutputs();
    homed_ = false;                       // a free lever may have been moved by hand
  }
  enabled_ = on;
}

float Motion::angle() const { return stepper ? stepper->getCurrentPosition() / STEPS_PER_DEG : 0.0f; }

bool Motion::moving() const { return stepper && stepper->isRunning(); }

void Motion::moveTo(float deg, float degPerSec) {
  if (!stepper || !enabled_) return;
  stepper->setSpeedInHz(toHz(degPerSec));
  stepper->moveTo(toSteps(deg));
}

void Motion::runForward(float degPerSec) {
  if (!stepper || !enabled_) return;
  stepper->setSpeedInHz(toHz(degPerSec));
  stepper->runForward();
}

void Motion::stopNow() {
  if (stepper) stepper->forceStop();
}

void Motion::setAngle(float deg) {
  if (stepper) stepper->setCurrentPosition(toSteps(deg));
}

// ---- homing: clear the switch, find it quickly, back off, touch it slowly, park at zero ----
void Motion::startHoming() {
  homed_ = false;
  pressedCount_ = 0;
  step_ = HomeStep::Clear;
  if (!stepper) return;
  enable(true);
  setAngle(0);
  // Start by moving away from home a little, so the switch is released and the lever approaches
  // it from the same side every time.
  moveTo(HOME_BACKOFF_DEG * 2, HOME_FAST_DEG_S);
}

Motion::HomeResult Motion::updateHoming(bool switchPressed) {
  if (!stepper) return HomeResult::Failed;
  // two consecutive readings, so a bounce doesn't count
  pressedCount_ = switchPressed ? pressedCount_ + 1 : 0;
  const bool pressed = pressedCount_ >= 2;

  switch (step_) {
    case HomeStep::Clear:                 // moving away from home so the switch is released
      if (moving()) break;
      if (switchPressed) return HomeResult::Failed;   // still pressed: switch wiring or motor direction is wrong
      searchStart_ = stepper->getCurrentPosition();
      stepper->setSpeedInHz(toHz(HOME_FAST_DEG_S));
      stepper->runBackward();
      step_ = HomeStep::Search;
      break;

    case HomeStep::Search:                // quick search toward home
      if (pressed) {
        stopNow();
        step_ = HomeStep::Backoff;
      } else if (labs(stepper->getCurrentPosition() - searchStart_) > toSteps(HOME_MAX_SEARCH_DEG)) {
        stopNow();
        return HomeResult::Failed;        // never found the switch
      }
      break;

    case HomeStep::Backoff:               // step off the switch again
      if (moving()) break;
      moveTo(angle() + HOME_BACKOFF_DEG, HOME_FAST_DEG_S);
      step_ = HomeStep::BackoffWait;
      break;

    case HomeStep::BackoffWait:
      if (moving()) break;
      if (switchPressed) return HomeResult::Failed;
      stepper->setSpeedInHz(toHz(HOME_SLOW_DEG_S));
      stepper->runBackward();
      step_ = HomeStep::Touch;
      break;

    case HomeStep::Touch:                 // slow touch: this trip point is the zero
      if (pressed) {
        stopNow();
        step_ = HomeStep::Zero;
      } else if (!moving()) {
        return HomeResult::Failed;
      }
      break;

    case HomeStep::Zero:
      if (moving()) break;
      setAngle(-HOME_OFFSET_DEG);
      moveTo(0, HOME_FAST_DEG_S);
      step_ = HomeStep::Park;
      break;

    case HomeStep::Park:
      if (moving()) break;
      homed_ = true;
      return HomeResult::Done;
  }
  return HomeResult::Running;
}

String Motion::driverStatus() {
  if (!tmcOk_) return "TMC2209: no UART reply (running on its own defaults)";
  String s = "TMC2209: ";
  s += driver.ot() ? "OVERTEMP " : "";
  s += driver.otpw() ? "hot " : "";
  s += driver.s2ga() || driver.s2gb() ? "SHORT " : "";
  s += driver.ola() || driver.olb() ? "open-coil? " : "";
  s += "current=" + String(driver.cs_actual()) + "/31 ";
  s += "microsteps=" + String(driver.microsteps());
  return s;
}
