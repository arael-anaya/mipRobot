# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Shared helpers for the log, analysis and plot scripts.
# ============================================================================
"""Read the CSV logs that log_run.py writes, and hold the plot style."""
import json
from pathlib import Path

import numpy as np

REPO = Path(__file__).resolve().parents[2]
DATA_DIR = REPO / "data"
FIG_DIR = REPO / "figures"
RESULTS_DIR = REPO / "results"

MODE_NAMES = {0: "lqr", 1: "pid", 2: "off"}
TESTS = ("balance", "push", "tilt5", "mass", "free")

# Colors match the blue Google Slides deck.
NAVY = "#13315C"
BLUE = "#1E6FD9"
LIGHT = "#DCE8F7"
ORANGE = "#E07A1F"
GRAY = "#5B6B7F"
MODE_COLORS = {"lqr": BLUE, "pid": ORANGE, "off": GRAY}

CSV_COLUMNS = ["t_s", "mode", "pos_m", "vel_mps", "theta_rad", "omega_radps",
               "u", "mark", "tripped"]


def load_log(path):
    """Return (data, meta). data maps column name to a numpy array."""
    path = Path(path)
    meta = {}
    rows = []
    with path.open() as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line.startswith("# meta:"):
                meta = json.loads(line[len("# meta:"):])
                continue
            if line.startswith("#") or line.startswith("t_s"):
                continue
            parts = line.split(",")
            if len(parts) != len(CSV_COLUMNS):
                continue
            try:
                rows.append([float(p) for p in parts])
            except ValueError:
                continue
    arr = np.array(rows, dtype=float).reshape(-1, len(CSV_COLUMNS))
    data = {name: arr[:, i] for i, name in enumerate(CSV_COLUMNS)}
    meta.setdefault("name", path.stem)
    meta.setdefault("file", str(path))
    if "mode" not in meta and len(arr):
        meta["mode"] = MODE_NAMES.get(int(np.median(data["mode"])), "lqr")
    if "test" not in meta:
        meta["test"] = next((t for t in TESTS if t in path.stem), "free")
    return data, meta


def find_logs(folder=DATA_DIR):
    return sorted(Path(folder).glob("*.csv"))


def watermark(fig, meta):
    """Stamp plots made from synthetic self-test data so they never pass as results."""
    if meta.get("synthetic"):
        fig.text(0.5, 0.5, "SYNTHETIC TEST DATA\nNOT A RESULT", ha="center",
                 va="center", fontsize=40, color="red", alpha=0.25,
                 rotation=20, weight="bold")


def style_axes(ax):
    ax.grid(True, color="#C9D6E8", linewidth=0.6)
    for side in ("top", "right"):
        ax.spines[side].set_visible(False)
    ax.tick_params(colors=NAVY)
    ax.yaxis.label.set_color(NAVY)
    ax.xaxis.label.set_color(NAVY)
