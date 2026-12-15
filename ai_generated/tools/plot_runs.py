# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Makes every results figure for the slides and report.
# ============================================================================
"""Plot every log in data/ into figures/.

  py ai_generated/tools/plot_runs.py

Writes:
  figures/runs/<run>.png            tilt, position and motor command vs time,
                                    marks as dashed lines, cutoffs shaded
  figures/push_response.png         tilt after every push, aligned at the mark,
                                    LQR vs PID, mean in bold (results slide)
  figures/tilt5_response.png        same for the 5 deg release test
  figures/metrics_lqr_vs_pid.png    bar chart of the main metrics
"""
import sys
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import warnings

import numpy as np

from analyze_runs import push_events, summarize_run
from miplog import (FIG_DIR, LIGHT, MODE_COLORS, NAVY, find_logs, load_log,
                    style_axes, watermark)

RAD2DEG = 180.0 / np.pi


def shade_trips(ax, t, tripped):
    on = False
    for i, v in enumerate(tripped > 0.5):
        if v and not on:
            start, on = t[i], True
        if on and (not v or i == len(t) - 1):
            ax.axvspan(start, t[i], color="#F4C7C3", alpha=0.6, lw=0)
            on = False


def plot_run(d, meta, outdir):
    t = d["t_s"] - d["t_s"][0]
    color = MODE_COLORS.get(meta["mode"], NAVY)
    fig, axs = plt.subplots(3, 1, figsize=(9, 6.5), sharex=True)
    axs[0].plot(t, d["theta_rad"] * RAD2DEG, color=color, lw=1.2)
    axs[1].plot(t, d["pos_m"] * 100, color=color, lw=1.2)
    axs[2].plot(t, d["u"], color=color, lw=1.0)
    axs[0].set_ylabel("tilt (deg)")
    axs[1].set_ylabel("position (cm)")
    axs[2].set_ylabel("motor command")
    axs[2].set_xlabel("time (s)")
    for ax in axs:
        for tm in d["t_s"][d["mark"] > 0.5] - d["t_s"][0]:
            ax.axvline(tm, color=NAVY, ls="--", lw=0.8)
        shade_trips(ax, t, d["tripped"])
        style_axes(ax)
    s = summarize_run(d, meta)
    title = f"{meta['mode'].upper()} {meta['test']} run: {meta['name']}"
    sub = f"balance {s['balance_s']} s, RMS tilt {s['rms_tilt_deg']} deg"
    if s.get("marks"):
        sub += f", {s['recovered']}/{s['marks']} marks recovered"
    fig.suptitle(title + "\n" + sub, color=NAVY, fontsize=11)
    watermark(fig, meta)
    fig.tight_layout()
    out = outdir / "runs" / f"{meta['name']}.png"
    out.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(out, dpi=200)
    plt.close(fig)
    return out


def plot_aligned(logs, test, out, window=(-0.5, 4.0)):
    fig, ax = plt.subplots(figsize=(8, 4.2))
    any_synth = False
    plotted = {}
    grid = np.arange(window[0], window[1], 0.01)
    for d, meta in logs:
        if meta["test"] != test:
            continue
        any_synth |= bool(meta.get("synthetic"))
        color = MODE_COLORS.get(meta["mode"], NAVY)
        t = d["t_s"]
        th = d["theta_rad"] * RAD2DEG
        for tm in t[d["mark"] > 0.5]:
            pre = (t >= tm - 2) & (t < tm)
            base = np.median(th[pre]) if pre.any() else 0.0
            sel = (t >= tm + window[0]) & (t <= tm + window[1])
            if sel.sum() < 5:
                continue
            dev = th[sel] - base
            early = (t[sel] >= tm) & (t[sel] <= tm + 1.5)
            # Flip so every push reads as positive, so pushes in both
            # directions add up instead of cancelling in the mean.
            sign = np.sign(dev[early][np.argmax(np.abs(dev[early]))]) if early.any() else 1.0
            dev = dev * (sign or 1.0)
            ax.plot(t[sel] - tm, dev, color=color, alpha=0.3, lw=1)
            plotted.setdefault(meta["mode"], []).append(
                np.interp(grid, t[sel] - tm, dev, left=np.nan, right=np.nan))
    if not plotted:
        plt.close(fig)
        return None
    for mode, traces in plotted.items():
        with warnings.catch_warnings():
            warnings.simplefilter("ignore", RuntimeWarning)
            mean = np.nanmean(np.vstack(traces), axis=0)
        ax.plot(grid, mean, color=MODE_COLORS.get(mode, NAVY), lw=2.6,
                label=f"{mode.upper()} mean of {len(traces)}")
    ax.axvline(0, color=NAVY, ls="--", lw=0.8)
    ax.axhspan(-1, 1, color=LIGHT, alpha=0.6, lw=0, label="±1° settle band")
    ax.set_xlabel("time after mark (s)")
    ax.set_ylabel("tilt from upright (deg),\nfirst swing positive")
    label = "push" if test == "push" else "release from 5°"
    ax.set_title(f"Tilt after each {label}", color=NAVY, weight="bold")
    ax.legend(frameon=False)
    style_axes(ax)
    if any_synth:
        watermark(fig, {"synthetic": True})
    fig.tight_layout()
    fig.savefig(out, dpi=200)
    plt.close(fig)
    return out


def plot_metrics(logs, out):
    rows = [summarize_run(d, m) for d, m in logs]
    ev = [e for d, m in logs for e in push_events(d, m)]
    modes = [m for m in ("lqr", "pid") if any(r["mode"] == m for r in rows)]
    if not modes:
        return None

    def vals(metric, mode):
        if metric == "recovery_s":
            return [e["recovery_s"] for e in ev if e["mode"] == mode and e["test"] == "push"
                    and e["recovery_s"] != ""]
        if metric == "balance_s":
            return [r["balance_s"] for r in rows if r["mode"] == mode and r["test"] == "balance"]
        return [r[metric] for r in rows if r["mode"] == mode and r["test"] == "balance"
                and r[metric] != ""]

    metrics = [("balance_s", "longest balance (s)"),
               ("rms_tilt_deg", "RMS tilt (deg)"),
               ("recovery_s", "push recovery (s)"),
               ("rms_u", "RMS motor command")]
    fig, axs = plt.subplots(1, len(metrics), figsize=(11, 3.6))
    for ax, (key, label) in zip(axs, metrics):
        for i, mode in enumerate(modes):
            v = vals(key, mode)
            if not v:
                continue
            y = max(v) if key == "balance_s" else float(np.mean(v))
            err = 0 if key == "balance_s" or len(v) < 2 else float(np.std(v, ddof=1))
            ax.bar(i, y, yerr=err, color=MODE_COLORS[mode], capsize=4, width=0.6)
            ax.text(i, y, f"{y:.2f}", ha="center", va="bottom", color=NAVY, fontsize=9)
        ax.set_xticks(range(len(modes)))
        ax.set_xticklabels([m.upper() for m in modes])
        ax.set_title(label, color=NAVY, fontsize=10)
        style_axes(ax)
    if any(m.get("synthetic") for _, m in logs):
        watermark(fig, {"synthetic": True})
    fig.tight_layout()
    fig.savefig(out, dpi=200)
    plt.close(fig)
    return out


def plot_all(paths, outdir=FIG_DIR):
    outdir = Path(outdir)
    outdir.mkdir(parents=True, exist_ok=True)
    logs = []
    for p in paths:
        d, meta = load_log(p)
        if len(d["t_s"]) >= 2:
            logs.append((d, meta))
    written = [plot_run(d, m, outdir) for d, m in logs]
    written.append(plot_aligned(logs, "push", outdir / "push_response.png"))
    written.append(plot_aligned(logs, "tilt5", outdir / "tilt5_response.png"))
    written.append(plot_metrics(logs, outdir / "metrics_lqr_vs_pid.png"))
    return [w for w in written if w]


def main():
    if any(a in ("-h", "--help") for a in sys.argv[1:]):
        print('Plot every log in data/ (or the files given) into figures/.\n\n  py ai_generated/tools/plot_runs.py\n  py ai_generated/tools/plot_runs.py data/lqr_push_20261215-140000.csv')
        return
    paths = [Path(a) for a in sys.argv[1:]] or find_logs()
    if not paths:
        sys.exit("No logs found in data/. Record one with log_run.py first.")
    for w in plot_all(paths):
        print("Wrote", w)


if __name__ == "__main__":
    main()
