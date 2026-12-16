"""Plot the CSV rows of a log from monitor.py.

    python tools/plot_log.py logs/20261212_101500.txt
    python tools/plot_log.py logs/x.txt --header "#t_ms,theta_deg,theta_rad,omega_rads,accel_deg"

Uses the last '#t_ms,...' header line in the file unless --header is given.
Each column is plotted against t_ms in its own panel.
"""
import argparse
import matplotlib.pyplot as plt


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("log")
    ap.add_argument("--header")
    args = ap.parse_args()

    header, rows = args.header, []
    for line in open(args.log, encoding="utf-8"):
        line = line.strip()
        if line.startswith("#t_ms") and not args.header:
            header, rows = line, []          # a new stream started, drop older rows
        elif line and not line.startswith("#"):
            rows.append(line)
    if not header:
        raise SystemExit("no '#t_ms,...' header found, pass --header")
    names = header.lstrip("#").split(",")
    data = []
    for row in rows:
        parts = row.split(",")
        if len(parts) != len(names):
            continue
        try:
            data.append([float(p) for p in parts])
        except ValueError:
            data.append([float(p) if p.replace('.', '', 1).replace('-', '', 1).isdigit() else float("nan") for p in parts])
    if not data:
        raise SystemExit("no rows matched the header")
    t = [(d[0] - data[0][0]) / 1000 for d in data]
    fig, axes = plt.subplots(len(names) - 1, 1, sharex=True, squeeze=False)
    for i, name in enumerate(names[1:], start=1):
        ax = axes[i - 1][0]
        ax.plot(t, [d[i] for d in data])
        ax.set_ylabel(name)
        ax.grid(True)
    axes[-1][0].set_xlabel("t (s)")
    plt.show()


if __name__ == "__main__":
    main()
