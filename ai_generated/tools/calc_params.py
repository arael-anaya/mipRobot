# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Arithmetic for the rows of measurements.md.
# ============================================================================
"""Turn raw measurements into the numbers measurements.md asks for.

  py ai_generated/tools/calc_params.py radius --distance-cm 44.0 --turns 2
  py ai_generated/tools/calc_params.py ticks --counts 1490 1502 1497 1495 1500
  py ai_generated/tools/calc_params.py ticks --counts 2990 3001 --turns 2
  py ai_generated/tools/calc_params.py inertia --mass-kg 0.30 --pivot-to-com-m 0.06 --period-s 0.62
  py ai_generated/tools/calc_params.py box --mass-kg 0.30 --width-m 0.06 --height-m 0.15
  py ai_generated/tools/calc_params.py bringup data/bringup_20261215-090000.txt

"bringup" reads a console log saved with log_run.py --raw and summarizes the
encoder, gyro, deadband and timing lines from the bring-up firmware.
"""
import argparse
import math
import statistics as st
import sys

G = 9.81


def radius(a):
    r = a.distance_cm / 100.0 / (2 * math.pi * a.turns)
    print(f"wheel radius r = {r:.5f} m  ->  WHEEL_RADIUS in src/common/config.h, r in design/lqr_design.py")


def ticks(a):
    per = [c / a.turns for c in a.counts]
    mean = st.mean(per)
    sd = st.stdev(per) if len(per) > 1 else 0.0
    print(f"counts per wheel rev = {mean:.1f} (sd {sd:.1f}, n={len(per)})  ->  TICKS_PER_REV")
    if sd > 0.01 * mean:
        print("  spread above 1%: check for missed edges or a slipping wheel")


def inertia(a):
    m, d, T = a.mass_kg, a.pivot_to_com_m, a.period_s
    I = m * G * d * (T / (2 * math.pi)) ** 2 - m * d ** 2
    print(f"body inertia about COM I = {I:.6f} kg m^2  ->  I in design/lqr_design.py")
    if I <= 0:
        print("  negative or zero: recheck the pivot distance and the period")


def box(a):
    I = a.mass_kg * (a.width_m ** 2 + a.height_m ** 2) / 12.0
    print(f"box estimate I = {I:.6f} kg m^2  ->  I in design/lqr_design.py")


def bringup(a):
    enc, gyro, dead, timing, i2c = [], [], [], [], []
    for line in open(a.path, errors="replace"):
        line = line.strip()
        if line.startswith("E,"):
            enc.append(line)
        elif line.startswith("G,"):
            gyro.append(line)
        elif line.startswith("D,"):
            dead.append(line)
        elif line.startswith("T,"):
            timing.append(line)
        elif line.startswith("S,"):
            i2c.append(line[2:])
    if i2c:
        print("I2C devices:", ", ".join(sorted(set(i2c))))
    if enc:
        last = enc[-1].split(",")
        print(f"last encoder counts: L={last[2]} R={last[3]}")
    for g in gyro:
        print("gyro", g[2:])
    for d in dead:
        print("deadband", d[2:])
    for t in timing:
        print("timing", t[2:])
    if not any([enc, gyro, dead, timing, i2c]):
        print("no bring-up lines found")


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("radius"); p.add_argument("--distance-cm", type=float, required=True)
    p.add_argument("--turns", type=float, default=1.0); p.set_defaults(fn=radius)
    p = sub.add_parser("ticks"); p.add_argument("--counts", type=float, nargs="+", required=True)
    p.add_argument("--turns", type=float, default=1.0); p.set_defaults(fn=ticks)
    p = sub.add_parser("inertia"); p.add_argument("--mass-kg", type=float, required=True)
    p.add_argument("--pivot-to-com-m", type=float, required=True)
    p.add_argument("--period-s", type=float, required=True); p.set_defaults(fn=inertia)
    p = sub.add_parser("box"); p.add_argument("--mass-kg", type=float, required=True)
    p.add_argument("--width-m", type=float, required=True)
    p.add_argument("--height-m", type=float, required=True); p.set_defaults(fn=box)
    p = sub.add_parser("bringup"); p.add_argument("path"); p.set_defaults(fn=bringup)
    a = ap.parse_args()
    a.fn(a)


if __name__ == "__main__":
    sys.exit(main())
