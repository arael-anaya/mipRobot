# ============================================================================
# AI-GENERATED FILE (Claude, Anthropic), Dec 14 2026, at Ari Anaya's request.
# Not written by Ari. Records a test run from the robot over USB serial.
# ============================================================================
"""Record one test run to data/<mode>_<test>_<time>.csv.

Needs the balancing firmware with the AI telemetry hooks (AI_GENERATED.md).

  py ai_generated/tools/log_run.py --mode lqr --test balance
  py ai_generated/tools/log_run.py --mode lqr --test push --note "finger flick"
  py ai_generated/tools/log_run.py --mode pid --test push --cmd "pid 12 0 1.3 0.08 0.14"
  py ai_generated/tools/log_run.py --raw            # serial console for bring-up

In --raw mode Enter on an empty line sends "x" (stop), and so does quitting.

While it runs:  Enter = mark a push / release,  q + Enter = stop,  Ctrl+C = stop.
Anything else you type is sent to the robot as a command (e.g. "status").
"""
import argparse
import json
import sys
import threading
import time
from datetime import datetime
from pathlib import Path

try:
    import serial
    from serial.tools import list_ports
except ImportError:
    sys.exit("pyserial missing: py -m pip install -r ai_generated/tools/requirements.txt")

from miplog import CSV_COLUMNS, DATA_DIR, MODE_NAMES, TESTS


def pick_port(requested):
    if requested:
        return requested
    ports = list(list_ports.comports())
    for p in ports:
        desc = f"{p.description} {p.manufacturer or ''}".lower()
        if "cp210" in desc or "silicon labs" in desc or "ch340" in desc:
            return p.device
    if len(ports) == 1:
        return ports[0].device
    names = ", ".join(p.device for p in ports) or "none"
    sys.exit(f"Could not pick a serial port (found: {names}). Pass --port COMx.")


def open_port(port, baud, reset):
    # port can also be socket://192.168.4.1:23 for the robot's WiFi console
    ser = serial.serial_for_url(port, do_not_open=True)
    ser.baudrate = baud
    ser.timeout = 0.1
    if not reset:
        # Keep DTR/RTS low so opening the port does not reboot the ESP32
        # (a reboot reruns the gyro calibration while you are holding it).
        ser.dtr = False
        ser.rts = False
    ser.open()
    return ser


def send(ser, text):
    ser.write((text.strip() + "\n").encode())


def keyboard(ser, state):
    while not state["stop"]:
        try:
            line = input()
        except EOFError:
            return
        if line.strip().lower() == "q":
            if state["raw"]:
                send(ser, "x")
            state["stop"] = True
            return
        if line.strip() == "":
            if state["raw"]:
                send(ser, "x")  # panic stop
            else:
                send(ser, "mark")
                state["marks"] += 1
                print(f"  MARK {state['marks']} at {time.time() - state['t0']:.1f} s")
        else:
            send(ser, line)


def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="COM port, e.g. COM5 (auto-detected if omitted)")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--mode", choices=["lqr", "pid", "off"], help="controller to select first")
    ap.add_argument("--test", choices=TESTS, default="free",
                    help="balance | push | tilt5 | mass | free")
    ap.add_argument("--note", default="", help="free text saved with the run")
    ap.add_argument("--added-mass-g", type=float, default=0.0, help="for --test mass")
    ap.add_argument("--seconds", type=float, default=0, help="stop after this many seconds")
    ap.add_argument("--cmd", action="append", default=[],
                    help="extra command to send before logging (repeatable)")
    ap.add_argument("--rate", type=int, default=2, help="log every Nth loop (2 = 100 Hz)")
    ap.add_argument("--reset", action="store_true", help="allow the ESP32 to reboot on connect")
    ap.add_argument("--raw", action="store_true",
                    help="console mode: save every line as text, send what you type")
    ap.add_argument("--outdir", default=str(DATA_DIR))
    args = ap.parse_args()

    port = pick_port(args.port)
    ser = open_port(port, args.baud, args.reset)
    time.sleep(2.0 if args.reset else 0.3)
    ser.reset_input_buffer()

    outdir = Path(args.outdir)
    outdir.mkdir(parents=True, exist_ok=True)
    stamp = datetime.now().strftime("%Y%m%d-%H%M%S")
    if args.raw:
        path = outdir / f"bringup_{stamp}.txt"
    else:
        path = outdir / f"{args.mode or 'cur'}_{args.test}_{stamp}.csv"

    state = {"stop": False, "marks": 0, "raw": args.raw, "t0": time.time()}
    meta = {"name": path.stem, "mode": args.mode, "test": args.test, "note": args.note,
            "added_mass_g": args.added_mass_g, "port": port,
            "started": datetime.now().isoformat(timespec="seconds"),
            "commands": args.cmd, "synthetic": False}

    if not args.raw:
        send(ser, "stop")
        time.sleep(0.1)
        if args.mode:
            send(ser, f"mode {args.mode}")
        for c in args.cmd:
            send(ser, c)
            time.sleep(0.05)
        send(ser, f"rate {args.rate}")
        time.sleep(0.1)
        send(ser, "start")

    print(f"Logging {port} -> {path}")
    enter = "STOP motors" if args.raw else "mark push/release"
    print(f"Enter = {enter}, q + Enter = quit, other text = command to robot")
    threading.Thread(target=keyboard, args=(ser, state), daemon=True).start()

    n_rows = 0
    last_print = 0.0
    buf = b""
    with path.open("w", newline="") as f:
        if not args.raw:
            f.write("# meta: " + json.dumps(meta) + "\n")
            f.write(",".join(CSV_COLUMNS) + "\n")
        try:
            while not state["stop"]:
                if args.seconds and time.time() - state["t0"] > args.seconds:
                    break
                buf += ser.read(4096)
                while b"\n" in buf:
                    raw, buf = buf.split(b"\n", 1)
                    line = raw.decode(errors="replace").strip()
                    if not line:
                        continue
                    if args.raw:
                        f.write(line + "\n")
                        print(line)
                        continue
                    if line.startswith("#"):
                        print(line)
                        continue
                    if not line.startswith("D,"):
                        continue
                    p = line.split(",")
                    if len(p) != 10:
                        continue
                    try:
                        t_s = int(p[1]) / 1000.0
                        mode_id = int(p[2])
                    except ValueError:
                        continue
                    if meta["mode"] is None:
                        meta["mode"] = MODE_NAMES.get(mode_id, "lqr")
                    f.write(f"{t_s:.3f}," + ",".join(p[2:]) + "\n")
                    n_rows += 1
                    now = time.time()
                    if now - last_print > 1.0:
                        last_print = now
                        theta_deg = float(p[5]) * 57.2958
                        flag = "  TRIPPED (motors off)" if p[9] == "1" else ""
                        print(f"  t={t_s:6.1f}s theta={theta_deg:+6.2f} deg "
                              f"pos={float(p[3]):+.3f} m u={float(p[7]):+.2f}{flag}")
        except KeyboardInterrupt:
            pass
        finally:
            state["stop"] = True
            send(ser, "x" if args.raw else "stop")
            time.sleep(0.2)
            ser.close()

    if args.raw:
        print(f"Saved console log: {path}")
        return
    if meta["mode"] is None:
        meta["mode"] = "lqr"
    # Rewrite the meta line now that the mode is known.
    text = path.read_text().splitlines()
    text[0] = "# meta: " + json.dumps(meta)
    path.write_text("\n".join(text) + "\n")
    if n_rows and not args.mode:
        stamp_name = path.with_name(path.name.replace("cur_", f"{meta['mode']}_", 1))
        path.rename(stamp_name)
        path = stamp_name
    print(f"Saved {n_rows} samples, {state['marks']} marks: {path}")
    if n_rows == 0:
        print("No data lines arrived. Check the hooks in main.cpp and the COM port.")
        return
    try:
        from analyze_runs import summarize_run
        from miplog import load_log
        data, m = load_log(path)
        for k, v in summarize_run(data, m).items():
            print(f"  {k}: {v}")
    except Exception as exc:  # summary is a convenience only
        print(f"(summary skipped: {exc})")


if __name__ == "__main__":
    main()
