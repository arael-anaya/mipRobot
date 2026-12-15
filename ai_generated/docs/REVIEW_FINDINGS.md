<!--
AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
Not written by Ari. Review of Ari's code at commit 36f16fb. Nothing in Ari's
files was changed: each fix below is for Ari to type himself.
-->
# Review of the balancing firmware (commit 36f16fb)

Nothing here has run on the real robot. Read top to bottom: items 1 to 3 stop
the robot from building or moving at all.

## 1. It probably will not compile: `ledcAttach` needs Arduino core 3.x (BLOCKING)

`src/actuators/motors.cpp` lines 11, 20, 21 use `ledcAttach(pin, freq, bits)` and
`ledcWrite(pin, duty)`. That is the Arduino-ESP32 **3.x** API. `platform = espressif32`
in `platformio.ini` installs core **2.0.x**, where those calls do not exist.

**Easiest fix (one line in `platformio.ini`):**

```ini
platform = https://github.com/pioarduino/platform-espressif32/releases/download/stable/platform-espressif32.zip
```

(pioarduino is the community build of PlatformIO's ESP32 platform with core 3.x.)
The first build downloads it, so do it while on Wi-Fi.

**Fallback if that will not download:** stay on core 2.x and use channels.

```cpp
// motors.cpp, motorsInit(), replace the two ledcAttach lines:
ledcSetup(0, PWM_FREQ_HZ, PWM_BITS);
ledcAttachPin(PIN_MOTOR_L_PWM, 0);
ledcSetup(1, PWM_FREQ_HZ, PWM_BITS);
ledcAttachPin(PIN_MOTOR_R_PWM, 1);

// motors.cpp, setMotor(): change the first parameter to the channel
static void setMotor(int channel, int in1, int in2, float v){
  ...
  ledcWrite(channel, (uint32_t)(fabsf(v) * PWM_MAX));
}

// motors.cpp, motorsSet(): pass 0 and 1 instead of the PWM pins
setMotor(0, PIN_MOTOR_L_IN1, PIN_MOTOR_L_IN2, left * MOTOR_L_SIGN);
setMotor(1, PIN_MOTOR_R_IN1, PIN_MOTOR_R_IN2, right * MOTOR_R_SIGN);
```

The AI bring-up firmware handles both cores on its own, so you can use it to
check wiring even before this is fixed.

## 2. `WHEEL_RADIUS = 0` and `TICKS_PER_REV = 0` make every command NaN (BLOCKING)

`encoders.cpp` line 52: `metersPerTick = 2*PI*0/0` is NaN. `pos` and `vel` become
NaN, so `u` is NaN, `constrain()` passes NaN through, both direction pins go LOW
and the wheels never turn. It will look like a wiring fault.

**Fix:** put the measured values into `src/common/config.h` lines 41 and 42
before the first balance attempt. Use the bring-up firmware and
`calc_params.py radius` / `ticks` (runbook step 2).

## 3. `K` is all zeros (BLOCKING)

`src/control/lqr.cpp` line 5. With zeros, `u = 0` always.

**Fix:** after the measurements go into `design/lqr_design.py`, run it and paste
the printed K. With the placeholder numbers it prints about
`[-1.0, -1.66, -11.77, -1.34]`; that is NOT the answer for the real robot.

```cpp
static const float K[4] = {k0, k1, k2, k3};  // from design/lqr_design.py, same order
```

**Sign check before the first balance:** with motors live and wheels off the
ground, tilt the robot forward by hand. The wheels must spin forward (driving
under the fall). If they spin backward, flip `IMU_SIGN` (if theta went negative
when leaning forward) or both `MOTOR_*_SIGN` (if the motors run the wrong way).
`aiToolsLog` output shows theta and u live, which makes this a 30 s check.

## 4. IMU byte order is not guaranteed (likely bug, quick fix)

`src/sensors/imu.cpp` lines 26, 28, 31: `(Wire.read() << 8) | Wire.read()`.
C++ does not say which `Wire.read()` runs first, so the compiler may swap the
high and low bytes. If it does, the angle is garbage and jumps around.

**Fix:** read into variables first.

```cpp
uint8_t b[14];
for (int i = 0; i < 14; i++) b[i] = Wire.read();
int16_t rax = (int16_t)((b[0] << 8) | b[1]);
int16_t raz = (int16_t)((b[4] << 8) | b[5]);
int16_t rgy = (int16_t)((b[10] << 8) | b[11]);
```

(Replaces lines 26 to 32. Bytes 0-5 accel x,y,z; 6-7 temperature; 8-13 gyro x,y,z.)
Check the axes with bring-up command `i`: if your tilt shows up on `ay` or `gx`
instead, change the indexes to match.

## 5. No serial output, so no data for the slides (missing feature)

`main.cpp` never prints. Solved by the AI telemetry module: add the 5 lines in
`AI_GENERATED.md`. Logging writes about 60 bytes per line at 100 Hz (half the 115200 baud capacity) and drops a line
instead of blocking if the serial buffer is full, so the 200 Hz loop is safe.

## 6. No PID baseline (slide 2 stretch goal, slide 11)

Provided by `src/ai_generated/ai_tools.cpp` (`mode pid`). Default gains are
stable in Ari's placeholder model; retune after the real K is known.

## 7. Smaller things worth knowing

- **Gyro calibration at boot** (`imu.cpp` lines 48-55) takes 1 s. Hold the robot
  still and upright during it, or omega is offset for the whole run.
- **Restart after a fall:** once `|theta|` is back under 0.5 rad the controller
  restarts at full gain, and `pos` still holds the distance travelled, so the
  robot can lurch when you stand it up. Pick it up, set it upright, and expect
  a jump. Optional fix: on a trip, `return` until the robot is near upright for
  1 s, and reset position (the AI tools mark tripped samples so the plots show it).
- **Balance angle offset:** if the IMU is not level, the true upright is not 0.
  Set `ref.theta` in `setup()` from a hand-held reading (measurements.md).
- **`tof.cpp`** is an empty stub; that is fine for the showcase (slide 11 lists it
  as future work).
- **Loop budget:** IMU read at 400 kHz is about 0.4 ms; check with bring-up
  command `t`. 5 ms is available at 200 Hz.
