# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Runs the whole pipeline on synthetic logs.
# ============================================================================
"""Make synthetic logs, analyze them and plot them into selftest/out/.

  py ai_generated/tools/selftest/run_selftest.py

If this finishes without errors, the scripts work on your PC. Nothing here
touches data/, figures/ or results/.
"""
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))

import make_synthetic  # noqa: E402
from analyze_runs import analyze  # noqa: E402
from miplog import find_logs  # noqa: E402
from plot_runs import plot_all  # noqa: E402

make_synthetic.main()
logs = find_logs(HERE / "out" / "data")
_, _, table = analyze(logs, HERE / "out" / "results")
print(table)
for w in plot_all(logs, HERE / "out" / "figures"):
    print("Wrote", w)
print("Self-test passed.")
