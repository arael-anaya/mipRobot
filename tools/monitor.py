"""Serial monitor that also logs everything to logs/<timestamp>.txt.

    python tools/monitor.py COM5            (port name from Device Manager)
    python tools/monitor.py socket://mip-robot.local:23      over WiFi
    python tools/monitor.py COM5 --send "s imu 50"     send a command at start

Type commands and press Enter, same as the PlatformIO monitor. Lines that start
with # are comments from the robot; the other lines are CSV rows. Use
tools/plot_log.py to plot a log.
"""
import argparse
import pathlib
import sys
import threading
import time
import serial


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--send", action="append", default=[], help="command to send at start (repeatable)")
    args = ap.parse_args()

    logdir = pathlib.Path(__file__).resolve().parent.parent / "logs"
    logdir.mkdir(exist_ok=True)
    logfile = logdir / time.strftime("%Y%m%d_%H%M%S.txt")
    ser = serial.serial_for_url(args.port, baudrate=args.baud, timeout=0.1)
    print(f"logging to {logfile}. Ctrl+C to quit.")

    def reader():
        with open(logfile, "w", encoding="utf-8") as f:
            while True:
                raw = ser.readline()
                if raw:
                    text = raw.decode("utf-8", "replace").rstrip()
                    print(text)
                    f.write(text + "\n")
                    f.flush()

    threading.Thread(target=reader, daemon=True).start()
    time.sleep(0.5)
    for cmd in args.send:
        ser.write((cmd + "\n").encode())
        time.sleep(0.2)
    try:
        for typed in sys.stdin:
            ser.write(typed.encode())
    except KeyboardInterrupt:
        pass
    finally:
        ser.write(b"stop\n")
        ser.close()


if __name__ == "__main__":
    main()
