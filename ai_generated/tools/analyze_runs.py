# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Computes the test metrics from the plan of work.
# ============================================================================
"""Compute metrics for every log in data/ and write results/.

  py ai_generated/tools/analyze_runs.py              # all logs in data/
  py ai_generated/tools/analyze_runs.py data/x.csv   # chosen logs

Writes results/run_metrics.csv (one row per run), results/push_metrics.csv
(one row per marked push) and results/results_table.md (LQR vs PID, same rows
as the results slide).

Metric definitions (also printed at the top of results_table.md):
  balance_s        longest stretch with the motors on and no tilt cutoff
  rms_tilt_deg     RMS of tilt about its median while balancing, leaving out
                   the 3 s after each mark
  rms_u, sat_pct   RMS motor command, and % of samples at the +-1 limit
  max_drift_m      largest distance from the starting position
  push / tilt5 marks: peak_deg = largest tilt away from the 2 s pre-mark
                   median in the 5 s after the mark; recovery_s = time from
                   the mark until tilt stays within 1 deg of that median for
                   0.5 s; fell = the cutoff tripped within 5 s.
"""
import csv
import sys
from pathlib import Path

import numpy as np

from miplog import RESULTS_DIR, find_logs, load_log

RAD2DEG = 180.0 / np.pi
SETTLE_DEG = 1.0
SETTLE_HOLD_S = 0.5
WINDOW_S = 5.0
PRE_S = 2.0
QUIET_AFTER_MARK_S = 3.0


def longest_run(mask, t):
    best = 0.0
    start = None
    for i, ok in enumerate(mask):
        if ok and start is None:
            start = t[i]
        if (not ok or i == len(mask) - 1) and start is not None:
            end = t[i]
            best = max(best, end - start)
            start = None
    return best


def mark_times(d):
    return d["t_s"][d["mark"] > 0.5]


def push_events(d, meta):
    t, th, tripped = d["t_s"], d["theta_rad"] * RAD2DEG, d["tripped"] > 0.5
    events = []
    for k, tm in enumerate(mark_times(d), start=1):
        pre = (t >= tm - PRE_S) & (t < tm) & ~tripped
        base = float(np.median(th[pre])) if pre.any() else 0.0
        win = (t >= tm) & (t <= tm + WINDOW_S)
        if not win.any():
            continue
        fell = bool(tripped[win].any())
        dev = np.abs(th[win] - base)
        tw = t[win]
        peak = float(dev.max())
        rec = float("nan")
        if not fell:
            inside = dev < SETTLE_DEG
            i_peak = int(np.argmax(dev))
            for i in range(i_peak, len(tw)):
                if inside[i]:
                    hold = (tw >= tw[i]) & (tw <= tw[i] + SETTLE_HOLD_S)
                    if inside[hold].all() and tw[hold][-1] - tw[i] >= SETTLE_HOLD_S * 0.9:
                        rec = float(tw[i] - tm)
                        break
        events.append({"run": meta["name"], "mode": meta["mode"], "test": meta["test"],
                       "mark": k, "t_mark_s": round(float(tm), 3),
                       "peak_deg": round(peak, 2),
                       "recovery_s": round(rec, 3) if np.isfinite(rec) else "",
                       "fell": fell})
    return events


def summarize_run(d, meta):
    t = d["t_s"]
    if len(t) < 2:
        return {"run": meta["name"], "samples": len(t)}
    on = (d["tripped"] < 0.5) & (d["mode"] != 2)
    quiet = on.copy()
    for tm in mark_times(d):
        quiet &= ~((t >= tm) & (t <= tm + QUIET_AFTER_MARK_S))
    th = d["theta_rad"] * RAD2DEG
    rms_tilt = float(np.sqrt(np.mean((th[quiet] - np.median(th[quiet])) ** 2))) if quiet.any() else float("nan")
    u = d["u"][on]
    pos = d["pos_m"][on]
    ev = push_events(d, meta)
    recs = [e["recovery_s"] for e in ev if e["recovery_s"] != ""]
    return {
        "run": meta["name"], "mode": meta["mode"], "test": meta["test"],
        "duration_s": round(float(t[-1] - t[0]), 2),
        "balance_s": round(longest_run(on, t), 2),
        "rms_tilt_deg": round(rms_tilt, 3),
        "rms_u": round(float(np.sqrt(np.mean(u ** 2))), 3) if len(u) else "",
        "sat_pct": round(float(np.mean(np.abs(u) >= 0.99) * 100), 1) if len(u) else "",
        "max_drift_m": round(float(np.max(np.abs(pos - pos[0]))), 3) if len(pos) else "",
        "marks": len(ev),
        "recovered": sum(1 for e in ev if not e["fell"]),
        "mean_recovery_s": round(float(np.mean(recs)), 3) if recs else "",
        "added_mass_g": meta.get("added_mass_g", 0),
        "synthetic": bool(meta.get("synthetic", False)),
    }


def fmt_mean_sd(vals, unit, digits=2):
    vals = [v for v in vals if v != "" and np.isfinite(v)]
    if not vals:
        return "[ ]"
    if len(vals) == 1:
        return f"{vals[0]:.{digits}f} {unit}"
    return f"{np.mean(vals):.{digits}f} ± {np.std(vals, ddof=1):.{digits}f} {unit} (n={len(vals)})"


def results_table(runs, events):
    def cell(mode, test, what):
        rs = [r for r in runs if r["mode"] == mode and r["test"] == test]
        es = [e for e in events if e["mode"] == mode and e["test"] == test]
        if what == "balance":
            if not rs:
                return "[ ]"
            best = max(r["balance_s"] for r in rs)
            return f"{best:.1f} s" + (" (goal met)" if best >= 60 else "")
        if what == "tilt5":
            if not es:
                return "[ ]"
            ok = sum(1 for e in es if not e["fell"])
            return f"{ok}/{len(es)} recovered"
        if what == "push":
            return fmt_mean_sd([e["recovery_s"] for e in es if e["recovery_s"] != ""], "s")
        if what == "rms":
            return fmt_mean_sd([r["rms_tilt_deg"] for r in rs], "deg")
        if what == "mass":
            if not rs:
                return "[ ]"
            best = max(r["balance_s"] for r in rs)
            g = max(r.get("added_mass_g", 0) or 0 for r in rs)
            return f"{best:.1f} s with +{g:.0f} g"
        return "[ ]"

    rows = [("Unassisted balance", "60 s", "balance", "balance"),
            ("Recovery from 5° tilt", "Recovers", "tilt5", "tilt5"),
            ("Recovery time after push", "Lower is better", "push", "push"),
            ("RMS tilt while balancing", "Lower is better", "balance", "rms"),
            ("Balance with added mass", "Stays up", "mass", "mass")]
    synthetic = any(r.get("synthetic") for r in runs)
    out = []
    if synthetic:
        out.append("> **SYNTHETIC SELF-TEST DATA. These numbers are NOT results.**\n")
    out.append("<!-- AI-GENERATED by ai_generated/tools/analyze_runs.py -->")
    out.append("| Test | Goal | LQR | PID |")
    out.append("|---|---|---|---|")
    for name, goal, test, what in rows:
        out.append(f"| {name} | {goal} | {cell('lqr', test, what)} | {cell('pid', test, what)} |")
    out.append("")
    out.append("Definitions: see the docstring of ai_generated/tools/analyze_runs.py.")
    return "\n".join(out) + "\n"


def write_csv(path, rows):
    if not rows:
        return
    keys = list(rows[0].keys())
    with open(path, "w", newline="") as f:
        w = csv.DictWriter(f, fieldnames=keys)
        w.writeheader()
        w.writerows(rows)


def analyze(paths, outdir=RESULTS_DIR):
    outdir = Path(outdir)
    outdir.mkdir(parents=True, exist_ok=True)
    runs, events = [], []
    for p in paths:
        d, meta = load_log(p)
        if len(d["t_s"]) < 2:
            print(f"skip {p} (no samples)")
            continue
        runs.append(summarize_run(d, meta))
        events.extend(push_events(d, meta))
    write_csv(outdir / "run_metrics.csv", runs)
    write_csv(outdir / "push_metrics.csv", events)
    table = results_table(runs, events)
    (outdir / "results_table.md").write_text(table)
    return runs, events, table


def main():
    if any(a in ("-h", "--help") for a in sys.argv[1:]):
        print('Summarize every log in data/ (or the files given) into results/run_metrics.csv, push_metrics.csv and results_table.md.\n\n  py ai_generated/tools/analyze_runs.py\n  py ai_generated/tools/analyze_runs.py data/lqr_push_20261215-140000.csv')
        return
    paths = [Path(a) for a in sys.argv[1:]] or find_logs()
    if not paths:
        sys.exit("No logs found in data/. Record one with log_run.py first.")
    runs, events, table = analyze(paths)
    for r in runs:
        print(r)
    print()
    print(table)
    print(f"Wrote {RESULTS_DIR}")


if __name__ == "__main__":
    main()
