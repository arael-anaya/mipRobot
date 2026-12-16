# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Fake logs to test the scripts tonight, before hardware.
# ============================================================================
"""Write SYNTHETIC logs (marked as such) so the pipeline can be tested.

  py ai_generated/tools/selftest/make_synthetic.py
  py ai_generated/tools/selftest/run_selftest.py

Logs go to ai_generated/tools/selftest/out/data, never to data/. Every figure
made from them carries a red SYNTHETIC watermark. Do not use them as results.
"""
import json
import sys
from pathlib import Path

import numpy as np

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from miplog import CSV_COLUMNS  # noqa: E402
from simulate_model import load_design, pid_as_gain, simulate  # noqa: E402

OUT = HERE / "out" / "data"
rng = np.random.default_rng(441)


def write_log(name, mode, test, t, X, U, marks, extra=None):
    OUT.mkdir(parents=True, exist_ok=True)
    meta = {"name": name, "mode": mode, "test": test, "synthetic": True,
            "note": "SYNTHETIC self-test data, not a result"}
    meta.update(extra or {})
    step = 2  # 200 Hz sim -> 100 Hz log, like the firmware default
    mark_idx = {int(round(tm * 200)) // step * step for tm in marks}
    mode_id = {"lqr": 0, "pid": 1}[mode]
    with (OUT / f"{name}.csv").open("w") as f:
        f.write("# meta: " + json.dumps(meta) + "\n")
        f.write(",".join(CSV_COLUMNS) + "\n")
        for i in range(0, len(t), step):
            th = X[i, 2] + rng.normal(0, 0.003)
            om = X[i, 3] + rng.normal(0, 0.02)
            f.write(f"{t[i]:.3f},{mode_id},{X[i,0]:.4f},{X[i,1]:.4f},{th:.5f},{om:.4f},"
                    f"{U[i]:.3f},{1 if i in mark_idx else 0},0\n")


def main():
    ns = load_design()
    A, B, K = ns["A"], ns["B"], np.atleast_2d(ns["K"])
    gains = {"lqr": K, "pid": pid_as_gain(12.0, 1.3, 0.08, 0.14)}
    for mode, Kg in gains.items():
        x0 = [0, 0, np.radians(0.5), 0]
        t, X, U = simulate(A, B, Kg, x0, 65.0)
        write_log(f"synthetic_{mode}_balance", mode, "balance", t, X, U, [])
        kicks = [(3.0, 0.8), (8.0, -0.9), (13.0, 1.0)]
        t, X, U = simulate(A, B, Kg, x0, 18.0, kicks=kicks)
        write_log(f"synthetic_{mode}_push", mode, "push", t, X, U, [k[0] for k in kicks])
        t, X, U = simulate(A, B, Kg, [0, 0, np.radians(5), 0], 5.0)
        write_log(f"synthetic_{mode}_tilt5", mode, "tilt5", t, X, U, [0.0])
        t, X, U = simulate(A, B, Kg, x0, 40.0)
        write_log(f"synthetic_{mode}_mass", mode, "mass", t, X, U, [], {"added_mass_g": 50})
    print("Wrote synthetic logs to", OUT)


if __name__ == "__main__":
    main()
