# Ampoule breaker firmware (ESP32, C++)

A PlatformIO project for VS Code. It homes the lever, waits for **start**, tares the load cell, then:

1. moves quickly to just short of the ampoule;
2. feeds slowly while reading the force;
3. stops at the first reading after the force collapses (the neck has snapped);
4. retracts and shows the peak force.

It faults and retracts on overload, no break, or a silent load cell. Every break's force curve is printed over USB as CSV.

## Files

| File | What it does |
|---|---|
| `include/config.h` | **Every pin, speed, angle and force limit.** Edit this, not the code. |
| `src/main.cpp` | The break-cycle state machine and the serial commands |
| `src/motion.cpp` | Stepper (FastAccelStepper), TMC2209 setup over UART, homing |
| `src/loadcell.cpp` | HX711 reading in newtons; tare and calibration, saved in flash |
| `src/ui.cpp` | 16×2 LCD, start/stop buttons, status LED, home switch |

Libraries (installed automatically): TMCStepper, FastAccelStepper, HX711 (bogde), LiquidCrystal. The ESP32 platform is pinned to `espressif32 @ 6.9.0` because FastAccelStepper doesn't build on the newest release yet.

## Setup

1. Install **VS Code**, then the **PlatformIO IDE** extension.
2. **File → Open Folder** → this `firmware` folder. PlatformIO downloads the toolchain the first time, which takes a few minutes.
3. Plug in the ESP32. Use the PlatformIO toolbar at the bottom: **✓ Build**, **→ Upload**, **🔌 Serial Monitor** (115200 baud).
4. If the upload hangs at "Connecting…", hold the ESP32's **BOOT** button until it starts.

## First power-up (do these in order)

1. **Set `AUTO_HOME = false`** in `config.h` for the very first run, and **leave the lever off the shaft** (or the ampoule out). Upload.
2. **Check the home switch.** Type `i` and press the switch by hand: it should change between `PRESSED` and `released`.
3. **Check the motor direction.**
   - Turn on the 12 V supply and type `r 5`. The shaft should turn the way that moves the lever **away from home, toward the ampoule**.
   - If it turns the other way, set `INVERT_DIR = true` and upload again.
   - If the motor buzzes without turning, the coil pairs are mixed up.
4. **Check the driver.** `i` shows whether the TMC2209 answered over UART.
   - If it says "no UART reply", check the 1 kΩ resistor, TX2/RX2, and that the 12 V supply is on.
   - Set `TMC_R_SENSE` to the value printed on your board's sense resistors ("R110" = 0.11).
5. **Calibrate the load cell.**
   - With nothing touching the nose, type `t` (tare).
   - Hang a known mass from the nose and type `c <grams>`, for example `c 500`. The calibration is saved and survives power-off.
   - Then press the nose by hand the way the glass will push it: the force should read **positive**. If not, type `f`.
6. **Home.** Fit the lever, set `AUTO_HOME = true` again (or just type `h`), and watch it find the switch and park at 0°.
7. **Find the contact angle.**
   - Load an ampoule and type `l` to stream the force.
   - Jog with `j 20`, `j 22`, `j 23` … until the force starts to rise.
   - Put that angle in `CONTACT_DEG`; the CAD predicts about 25°.
   - Leave `APPROACH_MARGIN_DEG` at 4° or more, so the fast move always stops well short of the glass.
8. **Run.** Press **start**, or type `s`.

## Serial commands

| Command | Action |
|---|---|
| `s` | Start a break cycle |
| `x` | Stop and retract |
| `h` | Home |
| `t` | Tare the load cell |
| `c <grams>` | Calibrate with a known mass (after `t`) |
| `f` | Flip the force sign |
| `j <deg>` | Move to an angle (after homing) |
| `r <deg>` | Move by an amount, even before homing |
| `o` / `O` | Motor off (lever free) / on and home |
| `l` | Toggle live force printing while idle |
| `i` | Status: state, angle, force, sample rate, switch, driver flags |
| `?` | Help |

## Saving the force data

During each break, the monitor prints `t_ms,angle_deg,force_N` lines, followed by a `# BREAK at … N` summary. To save them to a file, run the monitor with logging:

```bash
pio device monitor -b 115200 --filter log2file
```

Lines starting with `#` are comments, so the file opens in Excel or Python as CSV.

## Settings to check in `config.h`

- **`CEILING_N`** (90 N) is for the **10 kg** cell. While you're testing with the **5 kg** cell, lower it to about **55 N** so the cell isn't overloaded.
- **`MOTOR_RMS_mA`** (1000) is the motor current. The motor is rated 1580 mA. Raise it only if the lever stalls before the glass breaks.
- **`FEED_DEG_S`** (1°/s) is the slow-feed speed. Slower gives a cleaner break and more data points.
- **HX711 rate.** `i` reports the samples per second. At **10/s** (many boards' default) break detection still works but reacts more slowly. Set the HX711's **RATE** pin high for **80/s**.
- **`HAVE_LCD` / `HAVE_BUTTONS`** are off for now. Switch them on once the LCD (D32, D33, D25, D26, D27, D14) and buttons (Start D13; Stop D35 with a 10 kΩ pull-up to 3V3) are wired. Until then, use the serial commands `s` and `x`.
- **Pins:** the driver, load cell and home switch all use one side of a 30-pin ESP32 DevKit V1: STEP D18, DIR D19, EN D21, UART TX2/RX2, HX711 DT D22 / SCK D23, home switch D4, plus 3V3 and GND.

## Safety behaviour

- The stop button or `x` stops the lever immediately and retracts it.
- **Overload** (force above `CEILING_N`), **no break** (lever past `CONTACT_DEG + OVERTRAVEL_DEG`), and **load cell silent** (no reading for 0.4 s) each stop the motor, retract, and show a fault.
- **Start** clears a fault and re-homes.
- **Homing** gives up if it doesn't find the switch within 60° of travel, so a wiring mistake can't swing the lever far.
