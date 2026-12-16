# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Simulates Ari's model from design/lqr_design.py.
# ============================================================================
"""Simulate the balancing model from a 5 deg tilt, LQR vs the PID baseline.

It runs Ari's design/lqr_design.py as is (so A, B, K and every parameter come
from that file) and simulates the 200 Hz controller with the +-1 command limit.

  py ai_generated/tools/simulate_model.py
  py ai_generated/tools/simulate_model.py --tilt-deg 5 --seconds 3
  py ai_generated/tools/simulate_model.py --pid 12 1.3 0.08 0.14

Writes figures/model_lqr_vs_pid_5deg.png and prints the closed-loop poles.
The plot is a model prediction. Rerun it after the measured parameters go into
design/lqr_design.py.
"""
import argparse
import contextlib
import io
import runpy

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
from scipy.linalg import expm

from miplog import BLUE, FIG_DIR, NAVY, ORANGE, REPO, style_axes

LOOP_HZ = 200.0


def load_design():
    with contextlib.redirect_stdout(io.StringIO()):
        ns = runpy.run_path(str(REPO / "design" / "lqr_design.py"))
    return ns


def pid_as_gain(kp, kd, kpos, kvel):
    """PID baseline in ai_tools.cpp written as u = -K x (ki = 0)."""
    return -np.array([[kp * kpos, kp * kvel, kp, kd]])


def discretize(A, B, dt):
    n, m = A.shape[0], B.shape[1]
    M = np.zeros((n + m, n + m))
    M[:n, :n] = A
    M[:n, n:] = B
    E = expm(M * dt)
    return E[:n, :n], E[:n, n:]


def simulate(A, B, K, x0, seconds, kicks=(), dt=1.0 / LOOP_HZ):
    """kicks: list of (time_s, delta_omega_radps) added to the tilt rate."""
    Ad, Bd = discretize(A, B, dt)
    n_steps = int(seconds / dt)
    x = np.array(x0, dtype=float).reshape(4, 1)
    t = np.arange(n_steps) * dt
    X = np.zeros((n_steps, 4))
    U = np.zeros(n_steps)
    kick_steps = {int(round(tk / dt)): dw for tk, dw in kicks}
    for i in range(n_steps):
        if i in kick_steps:
            x[3, 0] += kick_steps[i]
        u = float(np.clip(-(K @ x)[0, 0], -1.0, 1.0))
        X[i] = x[:, 0]
        U[i] = u
        x = Ad @ x + Bd * u
    return t, X, U


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--tilt-deg", type=float, default=5.0)
    ap.add_argument("--seconds", type=float, default=3.0)
    ap.add_argument("--pid", type=float, nargs=4, metavar=("KP", "KD", "KPOS", "KVEL"),
                    default=[12.0, 1.3, 0.08, 0.14],
                    help="PID baseline gains (defaults match ai_tools.cpp)")
    ap.add_argument("--no-pid", action="store_true")
    args = ap.parse_args()

    ns = load_design()
    A, B, K = ns["A"], ns["B"], np.atleast_2d(ns["K"])
    x0 = [0.0, 0.0, np.radians(args.tilt_deg), 0.0]

    print("LQR K from design/lqr_design.py:", np.round(K, 4))
    print("LQR closed-loop poles:", np.round(np.linalg.eigvals(A - B @ K), 3))
    cases = [("LQR", K, BLUE)]
    if not args.no_pid:
        Kp = pid_as_gain(*args.pid)
        poles = np.linalg.eigvals(A - B @ Kp)
        print("PID as gain vector:", np.round(Kp, 4))
        print("PID closed-loop poles:", np.round(poles, 3),
              "(stable)" if np.all(poles.real < 0) else "(UNSTABLE in this model)")
        cases.append(("PID baseline", Kp, ORANGE))

    fig, axs = plt.subplots(3, 1, figsize=(8, 6.5), sharex=True)
    for name, gain, color in cases:
        t, X, U = simulate(A, B, gain, x0, args.seconds)
        axs[0].plot(t, np.degrees(X[:, 2]), color=color, lw=2, label=name)
        axs[1].plot(t, X[:, 0] * 100, color=color, lw=2)
        axs[2].plot(t, U, color=color, lw=2)
    axs[0].set_ylabel("tilt (deg)")
    axs[1].set_ylabel("wheel position (cm)")
    axs[2].set_ylabel("motor command")
    axs[2].set_xlabel("time (s)")
    axs[2].axhline(1, color="#999", ls=":", lw=1)
    axs[2].axhline(-1, color="#999", ls=":", lw=1)
    axs[0].legend(frameon=False)
    for ax in axs:
        style_axes(ax)
    fig.suptitle(f"Model prediction: recovery from a {args.tilt_deg:g}° tilt",
                 color=NAVY, weight="bold")
    fig.text(0.01, 0.005, "Parameters from design/lqr_design.py. Model output, not a measurement.",
             fontsize=8, color="#555")
    fig.tight_layout(rect=(0, 0.02, 1, 1))
    FIG_DIR.mkdir(exist_ok=True)
    out = FIG_DIR / f"model_lqr_vs_pid_{args.tilt_deg:g}deg.png"
    fig.savefig(out, dpi=200)
    print("Wrote", out)


if __name__ == "__main__":
    main()
