#!/usr/bin/env python3
"""Talk to the DTT-Trainer's serial console over the USB-serial-JTAG port.

Run this ON the box that holds the board (daoloth).

    dtt-serial.py send "s"                                  one line of live state
    dtt-serial.py send "d 50"                               inject a bench depth
    dtt-serial.py crop 100 320 120 30                       a panel crop, RGB565 base64 on stdout
    dtt-serial.py schedule "6:d 12" "200:d off" --hold 8     commands on a clock, one open port

The `schedule` mode exists because **opening this port resets the board**: the ESP32-S3's
USB-serial-JTAG treats the host's control-line handling at open as a reset, so every new
connection restarts the firmware. Anything that has to survive a test - a bench depth, a running
session - therefore needs ONE connection that stays open for the whole test. DTR and RTS are
also held low here, which is not enough on its own, but it costs nothing.
"""

import argparse
import sys
import time

import serial


def open_port(port, baud):
    ser = serial.Serial()
    ser.port = port
    ser.baudrate = baud
    ser.timeout = 0.2
    ser.dtr = False
    ser.rts = False
    ser.open()
    ser.dtr = False
    ser.rts = False
    return ser


def drain(ser, seconds):
    """Read whatever arrives for a while and pass it through.

    A second reader on this port - another helper, or a flash - takes it away, and the USB-serial-JTAG
    resets the chip on any open at all, so the loss arrives as 'readiness to read but returned no
    data'. That is not a fault of this run: say so and stop, instead of dying with a traceback.
    """
    end = time.time() + seconds
    out = []
    while time.time() < end:
        try:
            chunk = ser.read(8192)
        except serial.SerialException as err:
            print(f"\n--- the port went away: {err}")
            sys.stdout.flush()
            return "".join(out)
        if chunk:
            text = chunk.decode("utf-8", "replace")
            sys.stdout.write(text)
            sys.stdout.flush()
            out.append(text)
    return "".join(out)


def wait_for_console(ser, timeout):
    """Poll 's' until the console answers with its own state line.

    Opening the port resets the chip, and the console is polled by the trainer task, which starts
    well after the bootloader: a command sent during that gap is read by nobody and lost. This
    waits for proof that the task is running before anything else is sent.
    """
    deadline = time.time() + timeout
    while time.time() < deadline:
        reply = talk(ser, "s", 3.0)
        if "state level=" in reply:
            print("--- console is up")
            sys.stdout.flush()
            return True
    print("--- console never answered")
    return False


def talk(ser, line, wait):
    ser.reset_input_buffer()
    ser.write((line + "\n").encode())
    ser.flush()
    deadline = time.time() + wait
    parts = []
    while time.time() < deadline:
        try:
            chunk = ser.read(8192)
        except serial.SerialException as err:
            print(f"\n--- the port went away: {err}")
            sys.stdout.flush()
            return "".join(parts)
        if not chunk:
            continue
        text = chunk.decode("utf-8", "replace")
        sys.stdout.write(text)
        sys.stdout.flush()
        parts.append(text)
        if "end\n" in text or "ERR" in text:
            break
        deadline = time.time() + 1.0
    return "".join(parts)


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--port", default="/dev/ttyACM1")
    ap.add_argument("--baud", type=int, default=115200)
    ap.add_argument("--wait", type=float, default=2.0, help="seconds to listen after a command")
    ap.add_argument("--crop", nargs=4, type=int, metavar=("X", "Y", "W", "H"),
                    help="ask for a panel crop")
    ap.add_argument("--schedule", nargs="+", metavar="SEC:CMD",
                    help='commands on a clock from the open of the port, e.g. "6:d 12" "30:f 80 320 200 30"')
    ap.add_argument("--hold", type=float, default=0.0,
                    help="keep the port open this many seconds after the last scheduled command")
    ap.add_argument("command", nargs="*", help="console command words, e.g. 'd 50'")
    args = ap.parse_args()

    ser = open_port(args.port, args.baud)
    try:
        if args.schedule:
            tasks = []
            for item in args.schedule:
                secs, cmd = item.split(":", 1)
                tasks.append((float(secs), cmd))
            tasks.sort()
            t0 = time.time()
            for secs, cmd in tasks:
                while time.time() - t0 < secs:
                    drain(ser, 0.2)
                print(f"\n--- t={time.time() - t0:.1f}s send: {cmd}")
                sys.stdout.flush()
                talk(ser, cmd, max(args.wait, 20.0 if cmd.startswith("f ") else args.wait))
            drain(ser, args.hold)
            return

        command = ("f " + " ".join(str(v) for v in args.crop)) if args.crop else " ".join(args.command)
        if args.crop:
            args.wait = max(args.wait, 20.0)
        talk(ser, command, args.wait)
    finally:
        ser.close()


if __name__ == "__main__":
    main()
