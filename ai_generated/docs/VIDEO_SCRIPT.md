<!--
AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
Not written by Ari. A narration draft to edit into your own words.
Brackets [like this] are results to fill in from results/results_table.md.
About 4 to 5 minutes at a normal pace.
-->
# Video narration draft, one block per slide

**1. Title (10 s)**
Hi, I'm Ari Anaya. This is my MEGN441 final project: turning a MiP toy into a
self-balancing robot that runs on my own controller.

**2. Goal (30 s)**
A two-wheeled robot is an inverted pendulum: the moment control stops, it falls.
I stripped the toy's electronics and replaced them with an ESP32, an MPU6050 IMU
and a TB6612 motor driver, and wrote the firmware myself. Success meant 60 seconds
of balance with no help, and recovering from a 5 degree tilt. The stretch goal was
to compare LQR against a PID baseline on the same push test.

**3. Hardware (25 s)**
The IMU gives tilt rate from the gyro and a tilt angle from the accelerometer.
The two wheel encoders give position and speed. Everything feeds the ESP32,
which drives both motors through the H-bridge with PWM.

**4. Build steps (30 s)**
I did it in five steps: tear down and rewire, model the robot, design the
controller, measure the real parameters, then test and tune. [One line on what
the rebuild involved, over the before and after photos.]

**5. LQR (40 s)**
The controller uses four states: wheel position, wheel speed, tilt and tilt rate.
The model is the cart-pole equations plus a DC motor model, so the input is motor
voltage. LQR picks the gains that trade off error against effort; I weighted
tilt ten times higher than the rest. With my measured parameters the gains came
out as K = [paste K]. [If used: the model plot shows LQR and PID recovering from
5 degrees in simulation.]

**6. Firmware (35 s)**
A hardware timer runs the loop at 200 hertz. Each pass reads the IMU, fuses the
gyro and accelerometer in a complementary filter, 98 percent gyro, reads the
encoders, and checks a safety limit: past half a radian the motors cut out.
Then the LQR law sets the motor command. The gains are computed offline in Python.

**7. Measurements (30 s)**
The gains are only as good as the model, so I measured the robot first: wheel
radius [ ], [ ] encoder counts per wheel turn, mass, center of mass height,
and the motor constants. [One surprise from measuring, e.g. the motor deadband
was [ ] percent.]

**8. Results (45 s)**
Here is how it did against the goals. The robot balanced for [ ] seconds
[without help / before drifting]. RMS tilt was [ ] degrees. After a push it
peaked at [ ] degrees and was back within one degree in [ ] seconds.
[PID: Under the same pushes PID peaked at [ ] and settled in [ ], so LQR was
[better / similar / worse] because ...] This plot shows the tilt after each push,
lined up at the moment of the push.

**9. Demo (as long as the clip)**
Here it is balancing on its own, and here I push it. [Let the clip play.]

**10. Course tie-in and lessons (35 s)**
This project used most of the course: sensors and sensor fusion, PWM motor
drive through an H-bridge, timers, interrupts and I2C on the microcontroller,
and state-space control. The biggest lesson: measure the parameters before
tuning, because the gains depend on them. [What took longest or broke.]

**11. Next steps (20 s)**
With more time I would [finish tuning PID], add the time-of-flight sensor so it
holds a distance from a wall, drive it over Wi-Fi by moving its position target,
and swap the complementary filter for a Kalman filter. Thanks for watching.
