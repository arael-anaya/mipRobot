"""AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.

Summarizes every balancing run in the logs saved by monitor.py.

    python tools/run_report.py                 the newest log
    python tools/run_report.py logs/*.txt      several logs, oldest first

One row per run. A run is one unbroken stretch of driving over 1 s.
  time     seconds it stayed up
  end      why it ended: fell, or stopped by you
  drift    distance from the start at the end, and the largest distance (cm)
  wobble   RMS tilt around its average (deg)
  effort   RMS motor command, and % of the time at full power
  turned   change of heading (deg)
"""
import glob
import pathlib
import sys

import numpy as np

LOGS = pathlib.Path(__file__).resolve().parent.parent / "logs"


def runs(path):
    """Yields (settings, rows, how it ended)."""
    names, rows, preset, tuned = None, [], "?", False

    def done(why):
        out = (preset + (" tune" if tuned else ""), names, rows[:], why)
        rows.clear()
        return out

    for line in open(path, encoding="utf-8", errors="replace"):
        line = line.strip()
        if line.startswith("#"):
            if rows and line.startswith(("# fell", "# stopped", "# learned")):
                yield done("fell" if line.startswith("# fell") else "stopped")
            if line.startswith("# preset="):
                preset, tuned = line.split("=")[1].split()[0], False
            elif line.startswith("# tune "):
                tuned = True
            elif line.startswith("#t_ms"):
                names = line[1:].split(",")
            continue
        parts = line.split(",")
        if not names or "mode" not in names or len(parts) != len(names):
            continue
        mode = names.index("mode")
        if parts[mode] != "RUN":
            if rows:
                yield done("fell" if parts[mode] == "WAIT" else "stopped")
            continue
        try:
            rows.append([0.0 if i == mode else float(p) for i, p in enumerate(parts)])
        except ValueError:
            pass
    if rows:
        yield done("log ended")


def main():
    paths = [p for a in sys.argv[1:] for p in (glob.glob(a) or [a])]
    if not paths:
        logs = sorted(LOGS.glob("*.txt"))
        if not logs:
            raise SystemExit("no logs yet, record one with tools/monitor.py")
        paths = [logs[-1]]
    print(f"{'log':22}{'preset':10}{'time s':>7} {'end':10}{'end cm':>8}{'max cm':>8}"
          f"{'wobble':>8}{'effort':>8}{'full %':>8}{'turned':>8}")
    groups, found = {}, 0
    for path in paths:
        for label, names, rows, why in runs(path):
            a = np.array(rows)
            c = {n: a[:, i] for i, n in enumerate(names)}
            t = (c["t_ms"] - c["t_ms"][0]) / 1000
            if t[-1] < 1:
                continue
            found += 1
            pos, th, u = c["pos_m"] * 100, np.degrees(c["theta_rad"]), c["u"]
            wob, eff, full = th.std(), np.sqrt((u ** 2).mean()), (abs(u) > 0.99).mean() * 100
            yaw = c.get("yaw_rads")
            turned = np.degrees(np.sum(yaw[1:] * np.diff(t))) if yaw is not None else float("nan")
            print(f"{pathlib.Path(path).stem:22}{label:10}{t[-1]:7.1f} {why:10}{pos[-1]:8.1f}{abs(pos).max():8.1f}"
                  f"{wob:8.2f}{eff:8.2f}{full:8.1f}{turned:8.0f}")
            groups.setdefault(label, []).append((t[-1], abs(pos).max(), wob))
    if not found:
        print("no balancing runs over 1 s in these logs")
    for label, g in groups.items():
        m = np.mean(g, axis=0)
        print(f"average, {label}: {len(g)} runs, {m[0]:.1f} s, within {m[1]:.1f} cm, wobble {m[2]:.2f} deg")


if __name__ == "__main__":
    main()
