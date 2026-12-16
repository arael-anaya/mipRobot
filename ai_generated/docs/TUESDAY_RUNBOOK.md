<!--
AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
Not written by Ari.
-->
# Tuesday Dec 15 runbook: from parts to slide 8

Canvas is due **Tue Dec 15, 11:59 PM**. The showcase is **Wed Dec 16, 10:15**.
Robot Mech is also due Tuesday night, so this plan aims to have data by
mid-afternoon. All commands run from the repo root in PowerShell.

## 0. Setup (5 min, do it first, can be on Monday night)

```powershell
py -m pip install -r ai_generated/tools/requirements.txt
py ai_generated/tools/selftest/run_selftest.py   # should end with "Self-test passed."
```

The self-test makes fake data and runs every script. Its output goes to
`ai_generated/tools/selftest/out/` and is stamped SYNTHETIC; never use it in the slides.

## 1. Solder and assemble

Wiring is in `README.md`. Before power: continuity check STBY (GPIO 4) and both
PWM lines, and confirm the encoder board is on 3V3 (measurements.md).

## 2. Bring-up and measurements (45 min)

Flash the AI bring-up firmware (separate project, your balancing code is untouched):

```powershell
pio run -d ai_generated/bringup -t upload
py ai_generated/tools/log_run.py --raw         # console; everything is saved to data/bringup_*.txt
```

Type these single letters in the console, in order:

| Key | What it checks | Fill in |
|---|---|---|
| `s` | I2C scan: MPU6050 should show 0x68 | wiring |
| `i` | IMU axes stream. Tilt forward: which accel pair and which gyro axis move? `x` to stop | IMU axis, `IMU_SIGN` |
| `g` | Gyro bias and noise at rest (keep still 2 s) | sanity check |
| `t` | IMU read time vs the 5000 us budget | loop time |
| `z` then `e` | Zero, then stream the left encoder count. Turn the left wheel exactly one turn by hand, 5 times. Roll forward: counts should go up | `TICKS_PER_REV`, `ENC_L_SIGN` |
| `m` | **Wheels off the ground.** Each motor at +25% for a moment | `MOTOR_*_SIGN` |
| `d` | **Wheels off the ground.** Smallest duty that starts the left wheel | deadband (for the slides) |
| `r` | Distance sensor: card at a known distance, prints mV, distance, PASS/FAIL | calibration table in `src/sensors/tof.cpp` |
| `x` | Stop everything | |

Type `q` + Enter to leave the console. Then:

```powershell
py ai_generated/tools/calc_params.py bringup data/bringup_<time>.txt     # summary of the session
py ai_generated/tools/calc_params.py ticks --counts 1490 1502 1497 1495 1500
py ai_generated/tools/calc_params.py radius --distance-cm 22.0 --turns 1   # roll one turn on a table
py ai_generated/tools/calc_params.py box --mass-kg 0.30 --width-m 0.06 --height-m 0.15
```

(Use your numbers; the ones above are examples.) For inertia from a swing test
use `calc_params.py inertia --mass-kg ... --pivot-to-com-m ... --period-s ...`.

## 3. Put the numbers in your code (you type these)

1. `src/common/config.h`: `WHEEL_RADIUS`, `TICKS_PER_REV`, signs.
2. `design/lqr_design.py`: `m, M, l, I, r, V, R_m, kt, ke`. Run `py design/lqr_design.py`.
3. `src/control/lqr.cpp`: paste K.
4. `platformio.ini`: the core 3.x platform line (REVIEW_FINDINGS item 1), or the fallback.
5. `src/sensors/imu.cpp`: byte order fix (REVIEW_FINDINGS item 4).
6. `src/main.cpp`: the 5 telemetry lines from `AI_GENERATED.md`.
7. Model plot for slide 5 with the real numbers: `py ai_generated/tools/simulate_model.py`

Commit this as your own work before testing (it is): `git add -A src design platformio.ini && git commit -m "Measured params, K"`.

## 4. First balance (sign check first)

```powershell
pio run -t upload
py ai_generated/tools/log_run.py --mode off --test free --seconds 20
```

`mode off` keeps the motors at 0 but logs. Tilt the robot forward by hand:
theta and omega must go positive (else flip `IMU_SIGN`). Then hold it in the air
and run `--mode lqr --test free`: lean it forward and the wheels must spin
forward, under the fall (else flip both `MOTOR_*_SIGN`). Only then set it on the
floor with `--mode lqr --test balance`, held upright and **still for the first
second after boot** (gyro calibration).

## 5. Test runs (about 1 hour). One file per run.

Each command writes `data/<mode>_<test>_<time>.csv` and prints a summary.
Enter = mark (press it the moment you push or let go). `q` + Enter = stop.

| # | Command | What to do | Slide 8 row |
|---|---|---|---|
| 1-3 | `py ai_generated/tools/log_run.py --mode lqr --test balance --seconds 70` | Set it upright, hands off | 60 s balance |
| 4-6 | `py ai_generated/tools/log_run.py --mode lqr --test push --note "finger flick"` | Balance 5 s, then 3 pushes about 5 s apart, Enter at each push | push recovery |
| 7-9 | `py ai_generated/tools/log_run.py --mode lqr --test tilt5` | Hold it about 5° off, Enter as you let go; 3 releases | 5° recovery |
| 10 | `py ai_generated/tools/log_run.py --mode lqr --test mass --added-mass-g 50 --seconds 40` | Tape on a known mass | robustness (optional) |
| 11-13 | same as 4-6 with `--mode pid` | PID baseline, same pushes | LQR vs PID |
| 14 | same as 1 with `--mode pid` | PID balance | LQR vs PID |

If PID does not balance, change gains live without reflashing:
`--cmd "pid 14 0 1.5 0.08 0.14"` (kp ki kd kpos kvel). A failed PID run is still
a result for slide 8; say so.

**Film while you log.** The balance and push runs are the demo clip for slide 9.

## 6. All figures and the results table (2 min)

```powershell
py ai_generated/tools/make_all.py
```

| Output | Use it on |
|---|---|
| `results/results_table.md` | Slide 8 table (LQR and PID columns) |
| `figures/push_response.png` | Slide 8 plot placeholder (tilt vs time, pushes aligned) |
| `figures/tilt5_response.png` | Slide 8 or backup: 5° recovery |
| `figures/metrics_lqr_vs_pid.png` | Slide 8 or 11: LQR vs PID bars |
| `figures/model_lqr_vs_pid_5deg.png` | Slide 5: model prediction |
| `figures/runs/<run>.png` | One per run; best balance run is good for slide 7 or 9 |

Delete bad runs (false starts) from `data/` before this step, or move them to `data/junk/`.

## 7. Save and push the data

```powershell
powershell -ExecutionPolicy Bypass -File ai_generated/tools/push_data.ps1
```

It adds `data/`, `figures/`, `results/`, commits them and pushes. Your source
files are not included; commit those yourself.

## 8. Slides, video, submit

Insert the figures and table, fill the `[ADD ...]` boxes, record using
`ai_generated/docs/VIDEO_SCRIPT.md`, upload to Canvas before 11:59 PM.

## If something goes wrong

| Symptom | Likely cause |
|---|---|
| Build error about `ledcAttach` | REVIEW_FINDINGS item 1 |
| Wheels never move, u shows `nan` | REVIEW_FINDINGS item 2 |
| u is always 0 | K still zeros, or `mode off` |
| Robot runs away in the direction it leans | a sign is wrong (step 4) |
| Theta jumps randomly | IMU byte order (item 4) or wrong axis |
| `log_run.py` finds no port | pass `--port COM5` (Device Manager > Ports) |
| ESP32 reboots when the logger opens | that is normal with `--reset`; without it the logger avoids the reset |
| No `D,` lines arrive | the 5 telemetry lines are not in main.cpp, or the old firmware is flashed |
