<!--
AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
Not written by Ari.
-->
# What in this repo is AI-generated, and what is Ari's

**Rule of thumb:** everything under a folder named `ai_generated/`, plus this file,
`data/`, `figures/` and `results/` outputs made by those tools, is AI-generated.
Everything else is Ari's own work and was not changed.

## Ari's code (human-written, untouched)

| Path | What it is |
|---|---|
| `README.md`, `measurements.md` | Wiring, parts, measurement plan |
| `platformio.ini` | Balancing firmware build |
| `src/main.cpp` | 200 Hz loop, safety cutoff, LQR call |
| `src/common/config.h`, `src/common/state.h` | Pins and constants, state struct |
| `src/sensors/imu.*`, `encoders.*`, `tof.*` | IMU filter, encoder decoding, ToF stub |
| `src/actuators/motors.*` | TB6612FNG PWM and direction |
| `src/control/lqr.*` | LQR law `u = -K(x - ref)` |
| `design/lqr_design.py` | Model and LQR gain design |

## AI-generated files

Every file below starts with an `AI-GENERATED FILE (Claude, Anthropic)` header.

| Path | What it does |
|---|---|
| `AI_GENERATED.md` | This list |
| `src/ai_generated/ai_tools.h`, `ai_tools.cpp` | Serial telemetry (CSV lines), serial commands, PID baseline, LQR/PID/off switch. Wraps Ari's `lqrControl()`. |
| `ai_generated/bringup/platformio.ini`, `ai_generated/bringup/src/main.cpp` | Separate bring-up firmware: I2C scan, encoder counts, IMU axes, gyro bias, IMU timing, motor direction, deadband. Uses Ari's pin numbers from `config.h`. |
| `ai_generated/tools/requirements.txt` | Python packages |
| `ai_generated/tools/log_run.py` | Records one test run from the robot to `data/*.csv` (or a raw console log) |
| `ai_generated/tools/calc_params.py` | Turns raw measurements into wheel radius, ticks/rev, inertia; summarizes a bring-up log |
| `ai_generated/tools/miplog.py` | Shared log loader, paths, deck colors |
| `ai_generated/tools/analyze_runs.py` | Metrics per run and per push, `results/results_table.md` for slide 8 |
| `ai_generated/tools/plot_runs.py` | All data figures into `figures/` |
| `ai_generated/tools/simulate_model.py` | Simulates Ari's model, LQR vs PID from a 5° tilt |
| `ai_generated/tools/make_all.py` | Runs analyze + plots + simulation in one go |
| `ai_generated/tools/selftest/*` | Fake data that proves the pipeline works before real data exists |
| `ai_generated/docs/TUESDAY_RUNBOOK.md` | Step-by-step plan and commands for Tuesday |
| `ai_generated/docs/REVIEW_FINDINGS.md` | Bugs found in Ari's code, with fixes for Ari to type |
| `ai_generated/docs/VIDEO_SCRIPT.md` | Narration draft for each slide |
| `ai_generated/tools/push_data.ps1` | One-command git add/commit/push of data, figures, results |

Generated outputs (made by the tools above, from Ari's robot data): `data/`, `figures/`, `results/`.

## The 5 lines Ari adds to `src/main.cpp` to turn on logging

These are the only edits to Ari's files that the AI tools need. Ari types them himself.

```cpp
#include "ai_generated/ai_tools.h"      // with the other includes

aiToolsInit();                           // last line of setup()

// in loop(), inside the MAX_TILT branch, before return:
aiToolsLog(x, 0.0f, true);

float u = aiControl(x, ref);             // replaces: float u = lqrControl(x, ref);
aiToolsLog(x, u, false);                 // after motorsSet(u, u);
```

Without these lines the balancing firmware builds and runs exactly as Ari wrote it.
`aiControl()` in `mode lqr` (the default) returns Ari's `lqrControl()` unchanged.

## Building the bring-up firmware

It is its own PlatformIO project, so it does not mix with the balancing build:

```
pio run -d ai_generated/bringup -t upload
```

Or in VS Code: File > Open Folder > `ai_generated/bringup`, then Upload.
