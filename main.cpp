// Ampoule breaker firmware
//
// Cycle: home -> (start) tare -> rapid approach -> slow feed while reading force ->
// stop at the first sample after the force collapses (fracture) -> retract -> report.
// Faults (overload, no break, load cell silent, homing failed) stop the motor and retract.
//
// Serial monitor at 115200 baud; type ? for the command list. During each break the force
// curve is printed as CSV lines: t_ms,angle_deg,force_N.

#include <Arduino.h>

#include "config.h"
#include "loadcell.h"
#include "motion.h"
#include "ui.h"

namespace {

LoadCell cell;
Motion motion;
Ui ui;

enum class State { Homing, Idle, Approach, Feed, Arrest, Retract, Done, Fault };
State state = State::Homing;

uint32_t stateSince = 0;
uint32_t cycleStart = 0;
uint32_t cycleCount = 0;
float peakN = 0;
float peakAngle = 0;
float lastBreakN = 0;
String faultMsg;
String stopReason;           // set when the operator stops a cycle
bool liveForce = false;      // 'l' command: stream force continuously while idle
bool faultPending = false;   // retracting because of a fault

const char* stateName(State s) {
  switch (s) {
    case State::Homing: return "HOMING";
    case State::Idle: return "IDLE";
    case State::Approach: return "APPROACH";
    case State::Feed: return "FEED";
    case State::Arrest: return "ARREST";
    case State::Retract: return "RETRACT";
    case State::Done: return "DONE";
    case State::Fault: return "FAULT";
  }
  return "?";
}

void enter(State s) {
  state = s;
  stateSince = millis();
  Serial.printf("# state %s\n", stateName(s));
}

void fault(const String& why, bool retract) {
  motion.stopNow();
  faultMsg = why;
  Serial.printf("# FAULT: %s\n", why.c_str());
  if (retract && motion.homed()) {
    faultPending = true;
    enter(State::Retract);
  } else {
    enter(State::Fault);
  }
}

void startHoming() {
  faultMsg = "";
  motion.startHoming();
  enter(State::Homing);
}

bool canStart() { return state == State::Idle || state == State::Done; }

void startCycle() {
  if (!canStart()) return;
  if (!cell.calibrated()) {
    Serial.println("# Load cell not calibrated: tare with 't', then hang a known mass and type 'c <grams>'.");
    ui.show("CALIBRATE CELL", "SEE SERIAL");
    return;
  }
  if (!motion.homed()) {
    startHoming();
    return;
  }
  cell.tare();                              // lever at home, nothing touching the nose
  peakN = 0;
  peakAngle = 0;
  stopReason = "";
  cycleStart = millis();
  Serial.printf("# cycle %lu start\n", static_cast<unsigned long>(cycleCount + 1));
  Serial.println("t_ms,angle_deg,force_N");
  motion.moveTo(CONTACT_DEG - APPROACH_MARGIN_DEG, RAPID_DEG_S);
  enter(State::Approach);
}

void operatorStop(const char* where) {
  switch (state) {
    case State::Approach:
    case State::Feed:
    case State::Arrest:
      motion.stopNow();
      stopReason = "STOPPED";
      Serial.printf("# stopped by operator during %s\n", where);
      enter(State::Retract);
      break;
    case State::Homing:
      motion.stopNow();
      fault("STOPPED IN HOMING", false);
      break;
    default:
      break;
  }
}

void logSample() {
  Serial.printf("%lu,%.3f,%.2f\n", static_cast<unsigned long>(millis() - cycleStart), motion.angle(), cell.force());
}

// ---- serial commands --------------------------------------------------------------
void printHelp() {
  Serial.println(
      "# commands:\n"
      "#   s          start a break cycle\n"
      "#   x          stop (retract)\n"
      "#   h          home the lever\n"
      "#   t          tare the load cell (no load on the nose)\n"
      "#   c <grams>  calibrate: after 't', hang a known mass on the nose, then e.g. 'c 500'\n"
      "#   f          flip the force sign (if pressing the nose reads negative)\n"
      "#   j <deg>    jog the lever to an angle (idle only), e.g. 'j 10'\n"
      "#   r <deg>    move the lever by an amount, even before homing, e.g. 'r 5' (positive = away from home)\n"
      "#   o / O      motor outputs off (lever free) / on (then home)\n"
      "#   l          toggle live force printing while idle\n"
      "#   i          status");
}

void printStatus() {
  Serial.printf("# state=%s homed=%d angle=%.2f deg force=%.2f N raw=%ld\n", stateName(state), motion.homed(),
                motion.angle(), cell.force(), cell.raw());
  Serial.printf("# load cell: %s, %.1f counts/N, %.1f samples/s\n", cell.calibrated() ? "calibrated" : "NOT calibrated",
                cell.countsPerNewton(), cell.samplesPerSecond());
  Serial.printf("# home switch: %s   cycles: %lu   last break: %.1f N\n", Ui::homeSwitch() ? "PRESSED" : "released",
                static_cast<unsigned long>(cycleCount), lastBreakN);
  Serial.println("# " + motion.driverStatus());
  if (cell.samplesPerSecond() > 0 && cell.samplesPerSecond() < 40)
    Serial.println("# note: HX711 is in 10 Hz mode; set its RATE pin high for 80 Hz for sharper break detection");
}

void handleSerial() {
  static String line;
  while (Serial.available()) {
    char ch = Serial.read();
    if (ch == '\r') continue;
    if (ch != '\n') {
      if (line.length() < 40) line += ch;
      continue;
    }
    line.trim();
    if (line.isEmpty()) continue;
    char cmd = line[0];
    float arg = line.length() > 1 ? line.substring(1).toFloat() : NAN;
    line = "";

    switch (cmd) {
      case 's': startCycle(); break;
      case 'x': operatorStop("serial"); break;
      case 'h':
        if (state == State::Idle || state == State::Done || state == State::Fault) startHoming();
        break;
      case 't':
        if (motion.moving()) break;
        cell.tare();
        Serial.println("# tared");
        break;
      case 'c':
        if (motion.moving()) break;
        if (cell.calibrate(arg)) Serial.printf("# calibrated: %.1f counts/N (saved)\n", cell.countsPerNewton());
        else Serial.println("# calibration failed: tare with no load first, then 'c <grams>' with the mass hanging");
        break;
      case 'f':
        cell.flipSign();
        Serial.println("# force sign flipped (saved)");
        break;
      case 'j':
        if ((state == State::Idle || state == State::Done) && motion.homed() && !isnan(arg)) {
          float target = constrain(arg, -2.0f, CONTACT_DEG + OVERTRAVEL_DEG);
          motion.moveTo(target, HOME_FAST_DEG_S);
          Serial.printf("# jog to %.2f deg\n", target);
        }
        break;
      case 'r':
        if (!isnan(arg) && !motion.moving() && state != State::Approach && state != State::Feed && state != State::Homing) {
          float d = constrain(arg, -20.0f, 20.0f);
          motion.enable(true);
          motion.moveTo(motion.angle() + d, HOME_SLOW_DEG_S * 3);
          Serial.printf("# moving %.2f deg (watch which way the lever turns)\n", d);
        }
        break;
      case 'o':
        motion.enable(false);
        enter(State::Fault);
        faultMsg = "MOTOR OFF";
        Serial.println("# motor outputs off: the lever can be moved by hand. 'O' to re-enable and home.");
        break;
      case 'O': startHoming(); break;
      case 'l':
        liveForce = !liveForce;
        break;
      case 'i': printStatus(); break;
      case '?': printHelp(); break;
      default: Serial.println("# unknown command; ? for help"); break;
    }
  }
}

// ---- the state machine ---------------------------------------------------------------
void runStateMachine(bool newSample) {
  const float a = motion.angle();
  const float f = cell.force();

  switch (state) {
    case State::Homing:
      ui.show("HOMING...", "");
      ui.led(LedMode::Blink);
      switch (motion.updateHoming(Ui::homeSwitch())) {
        case Motion::HomeResult::Done:
          cell.tare();
          enter(State::Idle);
          break;
        case Motion::HomeResult::Failed:
          Serial.println("# homing failed: check the home switch wiring (try 'i'), and that 'r 5' moves the lever AWAY from home;");
          Serial.println("#   if it moves toward home instead, set INVERT_DIR in config.h");
          fault("HOMING FAILED", false);
          break;
        default:
          break;
      }
      break;

    case State::Idle:
      ui.show("READY  #" + String(cycleCount), "PRESS START");
      ui.led(LedMode::On);
      if (liveForce && newSample) Serial.printf("force %.2f N\n", f);
      break;

    case State::Approach:
      ui.show("APPROACH", String(f, 1) + " N");
      ui.led(LedMode::Blink);
      if (newSample) {
        logSample();
        if (f > TOUCH_N) {                   // touched earlier than expected: go straight to the slow feed
          motion.stopNow();
          Serial.printf("# early contact at %.2f deg\n", a);
          enter(State::Feed);
          break;
        }
      }
      if (!motion.moving()) {
        motion.runForward(FEED_DEG_S);
        enter(State::Feed);
      }
      break;

    case State::Feed:
      ui.show("FEED", String(f, 1) + " N");
      ui.led(LedMode::Blink);
      if (!motion.moving() && millis() - stateSince > 50) motion.runForward(FEED_DEG_S);   // after an early-contact stop
      if (newSample) {
        logSample();
        if (f > peakN) {
          peakN = f;
          peakAngle = a;
        }
        if (f > CEILING_N) {
          fault("OVERLOAD " + String(f, 0) + "N", true);
        } else if (peakN >= MIN_BREAK_N && f < BREAK_DROP_FRACTION * peakN) {
          motion.stopNow();                  // fracture: stop at once, before the nose drives through
          lastBreakN = peakN;
          cycleCount++;
          Serial.printf("# BREAK at %.2f N, %.2f deg (cycle %lu)\n", peakN, peakAngle, static_cast<unsigned long>(cycleCount));
          enter(State::Arrest);
        }
      }
      if (state != State::Feed) break;
      if (a > CONTACT_DEG + OVERTRAVEL_DEG) fault("NO BREAK", true);
      else if (millis() - cell.lastSampleMs() > 400) fault("LOAD CELL SILENT", true);
      break;

    case State::Arrest:                    // a short pause: the head falls clear before the lever moves back
      ui.show("BREAK OK", String(peakN, 1) + " N");
      if (!motion.moving() && millis() - stateSince > 300) enter(State::Retract);
      break;

    case State::Retract:
      ui.show(faultPending ? "FAULT:" : (stopReason.length() ? stopReason : String("RETRACT")),
              faultPending ? faultMsg : String(peakN, 1) + " N");
      if (millis() - stateSince < 20 || motion.moving()) break;   // let any stop finish, then move
      if (fabsf(a) > 0.05f) {
        motion.moveTo(0, RAPID_DEG_S);       // back to home
        break;
      }
      if (faultPending) {                    // at home
        faultPending = false;
        enter(State::Fault);
      } else if (stopReason.length()) {
        enter(State::Idle);
      } else {
        enter(State::Done);
      }
      break;

    case State::Done:
      ui.show("BREAK OK #" + String(cycleCount), String(lastBreakN, 1) + " N");
      ui.led(LedMode::On);
      break;

    case State::Fault:
      ui.show("FAULT:", faultMsg);
      ui.led(LedMode::FastBlink);
      break;
  }
}

}  // namespace

void setup() {
  Serial.begin(SERIAL_BAUD);
  delay(300);
  Serial.println("\n# Ampoule breaker firmware");
  ui.begin();
  ui.show("AMPOULE BREAKER", "STARTING...");
  ui.update();
  cell.begin();
  motion.begin();
  Serial.println("# " + motion.driverStatus());
  if (!cell.calibrated()) Serial.println("# load cell not calibrated yet: see '?'");
  printHelp();
  if (AUTO_HOME) {
    startHoming();
  } else {
    faultMsg = "NOT HOMED";
    enter(State::Fault);
    Serial.println("# AUTO_HOME is off: check direction with 'r 5', then home with 'h'");
  }
}

void loop() {
  handleSerial();
  bool newSample = cell.update();

  if (ui.stopPressed()) operatorStop("button");
  if (ui.startPressed()) {
    if (state == State::Fault) startHoming();   // start acknowledges a fault and re-homes
    else startCycle();
  }

  runStateMachine(newSample);
  ui.update();
}
