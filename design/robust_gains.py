"""AI-GENERATED FILE (Claude, Anthropic), at Ari Anaya's request.

Checks or searches LQR gains that keep the robot upright and in place across a
wide range of guessed motor strengths, friction and sensor errors. It compiles
ai_generated/sim/sim.cpp, which runs the robot's own control code. Needs g++.

    python design/robust_gains.py              check the gains in lqr_gains.h
    python design/robust_gains.py --search     look for better ones (about 10 min)
    python design/robust_gains.py --search --write    and put them in lqr_gains.h
"""
import argparse
import os
import pathlib
import re
import subprocess
import sys
import tempfile

REPO = pathlib.Path(__file__).resolve().parent.parent
GAINS = REPO / "src" / "control" / "lqr_gains.h"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--search", action="store_true")
    ap.add_argument("--write", action="store_true")
    ap.add_argument("--tries", type=int, default=2500, help="per CPU core")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as tmp:
        exe = pathlib.Path(tmp) / "sim.exe"
        sources = ["ai_generated/sim/sim.cpp", "src/control/autotune.cpp", "src/control/lqr.cpp"]
        subprocess.run(["g++", "-O3", "-ffast-math", "-Isrc", *sources, "-o", str(exe)], cwd=REPO, check=True)
        if not args.search:
            return subprocess.run([str(exe), "test"]).returncode
        jobs = [subprocess.Popen([str(exe), "search", str(args.tries), str(seed)],
                                 stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, text=True)
                for seed in range(1, max(2, (os.cpu_count() or 2) - 1))]
        found = [[float(v) for v in out.split()] for out in (j.communicate()[0] for j in jobs) if out.strip()]
    if not found:
        print("No gains passed every case. Try more --tries.")
        return 1
    k = min(found)[1:]
    print("best K =", k)
    if args.write:
        text = GAINS.read_text()
        new = "LQR_K[4] = {" + ", ".join(f"{v:.4f}f" for v in k) + "}"
        GAINS.write_text(re.sub(r"LQR_K\[4\] = \{.*?\}", new, text))
        print("written to", GAINS)
    return 0


if __name__ == "__main__":
    sys.exit(main())
