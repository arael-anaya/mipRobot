# Measurements to take from hardware

Fill in the "Value" column, then copy each value to the file listed. Until then the code compiles but the numbers are placeholders.

## Wheels and encoders

| Value | Where it goes | How to measure | Value |
|---|---|---|---|
| Wheel radius (m) | `WHEEL_RADIUS` in `src/common/config.h`, `r` in `design/lqr_design.py` | Given: 2.65 in diameter, so r = 0.033655 m (already entered). Optional check: roll the wheel one full turn on a table, expect about 211.5 mm (8.33 in). | 0.033655 |
| Counts per wheel revolution | `TICKS_PER_REV` in `src/common/config.h` | Print the raw count, turn the wheel exactly one revolution by hand, record the count. Repeat 5 times and average. This counts every edge on A and B (x4 decoding). | 2142.8 (left wheel: 2092, 2130, 2151, 2131, 2210) |
| Encoder direction, left wheel | `ENC_L_SIGN` in `src/common/config.h` | Roll the robot forward by hand. If the count goes down, flip the sign. The right encoder is faulty and unused. | -1 (tested: counts down driving forward) |
| Encoder logic high voltage (V) | Must be 3.3 V or less | Meter or scope on A and B while turning the wheel. | |
| Phase relationship of A and B | Confirms quadrature | Scope, or check that the count moves both ways when the wheel is turned both ways. | |

## Motors

| Value | Where it goes | How to measure | Value |
|---|---|---|---|
| Motor direction, left | `MOTOR_L_SIGN` in `src/common/config.h` | Command a positive value with wheels off the ground. Forward should be the same as for the right wheel. | +1 |
| Motor direction, right | `MOTOR_R_SIGN` in `src/common/config.h` | Same as left. | +1 |
| Winding resistance (ohm) | `R_m` in `design/lqr_design.py` | Meter across the motor terminals, with the motor disconnected. Turn the shaft to a few positions and average, since brushed motors vary. | 7.5 |
| Stall current (A) | Must be under 3.2 A (README) | Battery voltage divided by winding resistance, or measure with a current limited supply. | |
| Torque constant kt (N m / A) | `kt` in `design/lqr_design.py` | No datasheet exists. Set kt = ke (ideal DC motor, SI units) using the wheel-shaft ke below. | |
| Back-EMF constant ke at the wheel shaft (V s / rad) | `ke` in `design/lqr_design.py` | Motor is hidden, so measure at the wheel. Wheels off the ground, drive at 100% duty, read battery voltage Vb and wheel speed w (rad/s) from the encoder (counts/s / TICKS_PER_REV * 2π). ke = (Vb - I0 * 7.5) / w, where I0 is the no-load current (skip the correction if you cannot measure it, the error is small). This includes the gearbox, so no gear ratio is needed. | |
| Gear ratio, motor to wheel | Not needed | Skipped. The wheel-shaft ke above already includes it. | n/a |
| Battery voltage under load (V) | `V` in `design/lqr_design.py` | Meter across the battery while the motors run. It sags from the no-load value. | |

## Robot body

| Value | Where it goes | How to measure | Value |
|---|---|---|---|
| Body mass (kg) | `m` in `design/lqr_design.py` | Wait until everything is soldered and assembled. Weigh the whole robot, then subtract the cart mass below. | |
| Cart mass: wheels + bottom section (kg) | `M` in `design/lqr_design.py` | Wheels plus the whole bottom section, weighed together. | 0.10495 |
| Center of mass height above the axle (m) | `l` in `design/lqr_design.py` | Balance the body on a knife edge or a pencil to find the COM, then measure from the axle line. Or hang it from two points and intersect the plumb lines. | |
| Body inertia about its COM (kg m^2) | `I` in `design/lqr_design.py` | Swing it as a pendulum from a pivot at a known distance d from the COM, measure the period T, then I = m g d (T / 2π)^2 - m d^2 (small angles). Or estimate it as a box, I = m (w^2 + h^2) / 12. | |
| Balance angle offset (rad) | `THETA_REF` in `src/common/config.h` | Hold the robot where it balances by hand and read `theta`. If the IMU is not mounted level, the true upright is not zero. | -0.137 (3 readings: -0.1364, -0.1372, -0.1387) |

## IMU

| Value | Where it goes | How to measure | Value |
|---|---|---|---|
| IMU tilt axis | `IMU_ACC_*_AXIS`, `IMU_GYRO_AXIS` in `src/common/config.h` | Tilt the robot forward and print each axis. The right pair of accelerometer axes changes, and the matching gyro axis shows rotation. | up = +ax, forward = az, gyro = gy |
| IMU sign | `IMU_SIGN` in `src/common/config.h` | Leaning forward should give positive theta and omega. | -1 |
| Gyro bias at rest (rad/s) | Calibrated automatically at startup | Print `omega` at rest after boot. It should be about 0. If it is large, the calibration ran while the robot was moving. | x -0.0241, y -0.0161, z -0.0309 (robot still) |
| Complementary filter alpha | `COMP_ALPHA` in `src/common/config.h` | Start at 0.98. Lower it if theta drifts, raise it if theta is noisy when the robot is shaken. | 0.98 (hand-rocking test only) |

## Loop and wiring

| Value | Where it goes | How to measure | Value |
|---|---|---|---|
| Loop time per iteration (us) | `LOOP_HZ` in `src/common/config.h` | Time one pass of `loop()` with `micros()`. It must be well under 5 ms at 200 Hz. | |
| Encoder supply voltage | README | Check what the encoder board is meant to run from. Power it from 3V3. | |
| IR LED drive on the encoder board | README | Check for a series resistor on the LED side before powering it. | |
| Distance sensor model, supply and output range | README, `src/sensors/tof.cpp` | Looks like a Sharp GP2Y0A-series analog IR sensor (3-pin JST: red Vcc, black GND, yellow Vo). Not I2C. Check the label on the top or side of the case for the model. Power it from 5 V, meter Vo at a few known distances (a ruler and a flat card) to build a voltage-to-distance table. Keep Vo at or below 3.3 V into the ESP32. | |

## After K is computed

| Value | Where it goes | How to measure | Value |
|---|---|---|---|
| LQR gains K | `K[4]` in `src/control/lqr.cpp` | Run `design/lqr_design.py` with the values above and paste the printed K. | |
| Q and R weights | `Q`, `R` in `design/lqr_design.py` | Tune on the real robot. Raise the theta entry of Q for a stiffer response. | |
| Maximum safe tilt (rad) | `MAX_TILT` in `src/common/config.h` | Start at 0.5. Lower it if the robot recovers poorly past a certain angle. | |
