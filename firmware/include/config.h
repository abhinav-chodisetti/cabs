// config.h: every pin, geometry number and limit the firmware uses.
// Change values here; nothing else should need editing for a hardware change.
#pragma once
#include <Arduino.h>

// ---- pins (ESP32 GPIO), matching the wiring table ---------------------------
// The motor driver, load cell and home switch all sit on ONE side of a 30-pin DOIT ESP32 DevKit V1
// (the side with 3V3 and GND): D23 D22 TX2 RX2 D21 D19 D18 D4 GND 3V3.  On the board, "D18" = GPIO 18.
constexpr uint8_t PIN_STEP = 18;        // D18
constexpr uint8_t PIN_DIR = 19;         // D19
constexpr uint8_t PIN_EN = 21;          // D21, TMC2209 EN: LOW = motor powered
constexpr uint8_t PIN_TMC_RX = 16;      // RX2, straight to the driver's UART pin
constexpr uint8_t PIN_TMC_TX = 17;      // TX2, through 1 kOhm to the driver's UART pin
constexpr uint8_t PIN_HX_DT = 22;       // D22
constexpr uint8_t PIN_HX_SCK = 23;      // D23
constexpr uint8_t PIN_HOME = 4;         // D4, micro-switch NC contact (COM to GND): HIGH = pressed = at home

// Later: LCD and buttons go on the OTHER side of the board.
constexpr uint8_t PIN_START = 13;       // D13, button to GND
constexpr uint8_t PIN_STOP = 35;        // D35, button to GND, plus a 10 kOhm resistor from D35 to 3V3 (this pin has no internal pull-up)
constexpr uint8_t PIN_LED = 2;          // D2 (also the board's own blue LED)
constexpr uint8_t PIN_LCD_RS = 32, PIN_LCD_E = 33, PIN_LCD_D4 = 25, PIN_LCD_D5 = 26, PIN_LCD_D6 = 27, PIN_LCD_D7 = 14;

// Parts not wired yet are switched off so the firmware runs without them.
constexpr bool HAVE_LCD = false;        // set true once the LCD is wired
constexpr bool HAVE_BUTTONS = false;    // set true once the buttons are wired; until then use s = start, x = stop
constexpr bool AUTO_HOME = false;        // home at power-up; set false for the very first power-up (see README)

// ---- motor and drive train ----------------------------------------------------
constexpr int MOTOR_STEPS_PER_REV = 200;   // 1.8 degree stepper
constexpr int MICROSTEPS = 8;              // set over UART; also the TMC2209's default with MS1/MS2 open
constexpr float GEAR_RATIO = 20.0f;        // MG20 planetary gearbox
constexpr float STEPS_PER_DEG = MOTOR_STEPS_PER_REV * MICROSTEPS * GEAR_RATIO / 360.0f;   // = 88.9
constexpr bool INVERT_DIR = false;         // flip if the lever moves the wrong way (positive = toward the ampoule)

// TMC2209 (UART)
constexpr float TMC_R_SENSE = 0.11f;       // ohms; printed on the sense resistors, e.g. "R110" = 0.11  (CHECK YOUR BOARD)
constexpr uint8_t TMC_ADDRESS = 0b00;      // MS1, MS2 unconnected
constexpr uint16_t MOTOR_RMS_mA = 1000;    // running current; motor is rated 1580 mA
constexpr float HOLD_FRACTION = 0.5f;      // current while standing still, as a fraction of running current

// ---- lever geometry and speeds (degrees of the lever, i.e. gearbox output) --------
constexpr float CONTACT_DEG = 25.0f;       // angle from home where the nose meets the ampoule (from the CAD; refine on the machine)
constexpr float APPROACH_MARGIN_DEG = 4.0f;// rapid move stops this far before contact, then the slow feed takes over
constexpr float OVERTRAVEL_DEG = 6.0f;     // fault if the lever passes CONTACT_DEG by this much without a break
constexpr float RAPID_DEG_S = 30.0f;       // approach and retract speed
constexpr float FEED_DEG_S = 1.0f;         // slow feed while loading the glass
constexpr float ACCEL_DEG_S2 = 120.0f;
constexpr float HOME_FAST_DEG_S = 10.0f;   // first, quick search for the switch
constexpr float HOME_SLOW_DEG_S = 1.0f;    // second, slow touch for a repeatable zero
constexpr float HOME_BACKOFF_DEG = 2.0f;
constexpr float HOME_MAX_SEARCH_DEG = 60.0f;   // give up (fault) if the switch isn't found within this travel
                                               // (kept short so a reversed motor can't swing the lever far the wrong way)
constexpr float HOME_OFFSET_DEG = 0.0f;    // where "0 deg" sits relative to the switch trip point

// ---- force and break detection --------------------------------------------------
constexpr float TOUCH_N = 1.0f;            // force that counts as the nose touching the head
constexpr float MIN_BREAK_N = 10.0f;       // a peak must exceed this before a drop can count as a break
constexpr float BREAK_DROP_FRACTION = 0.5f;// a break is declared when force falls below this fraction of the peak
constexpr float CEILING_N = 90.0f;         // fault: stop if force ever exceeds this (10 kg cell is rated ~98 N)
constexpr int TARE_SAMPLES = 16;

// ---- user interface ------------------------------------------------------------
constexpr uint32_t DEBOUNCE_MS = 30;
constexpr uint32_t LCD_REFRESH_MS = 150;
constexpr uint32_t SERIAL_BAUD = 115200;
