# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. One command for every figure and table.
# ============================================================================
"""Regenerate every figure and the results table.

  py ai_generated/tools/make_all.py

Runs analyze_runs.py and plot_runs.py on data/*.csv, and simulate_model.py on
design/lqr_design.py. Outputs go to results/ and figures/.
"""
import subprocess
import sys
from pathlib import Path

from analyze_runs import analyze
from miplog import FIG_DIR, RESULTS_DIR, find_logs
from plot_runs import plot_all

HERE = Path(__file__).resolve().parent


def main():
    logs = find_logs()
    if logs:
        _, _, table = analyze(logs)
        print(table)
        for w in plot_all(logs):
            print("Wrote", w)
    else:
        print("No logs in data/ yet: skipping run plots and the results table.")
    subprocess.run([sys.executable, str(HERE / "simulate_model.py")], check=False)
    print(f"\nFigures: {FIG_DIR}\nTables:  {RESULTS_DIR}")


if __name__ == "__main__":
    main()
