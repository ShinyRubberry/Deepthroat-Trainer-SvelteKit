#!/usr/bin/env python3
"""Flash the merged webflash image for one PlatformIO env, after checking the board.

The merged image is board-specific: the same code drives different pins on the
two Waveshare AMOLED boards, so the wrong env boots but leaves the panel dark and
the touch dead. The boards are told apart by their flash size, which esptool
reports over USB: 8 MB on the ESP32-S3-Touch-AMOLED-1.32 and 16 MB on the
ESP32-S3-Touch-AMOLED-1.75. This script reads the expected size from the env's
board JSON, reads the actual size from the chip, and refuses to write on a
mismatch.

usage:
    scripts/flash.py -e amoled-175                 # port auto-detected
    scripts/flash.py -e amoled-175 -p /dev/tty.usbmodem101

Options: --image (default: the newest
build/merged/DTT-Trainer_<env>_*_webflash.bin), --baud, --dry-run (check only).

Run it with a Python that has esptool: the PlatformIO one, for example,
~/.platformio/penv/bin/python scripts/flash.py -e amoled-175
"""

import argparse
import configparser
import glob
import json
import os
import re
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))

MB = 1024 * 1024


def esptool_base():
    """The esptool command prefix: this interpreter's module, or a binary on PATH."""
    if subprocess.run([sys.executable, "-m", "esptool", "version"],
                      capture_output=True).returncode == 0:
        return [sys.executable, "-m", "esptool"]
    for name in ("esptool", "esptool.py"):
        path = shutil.which(name)
        if path:
            return [path]
    sys.exit("esptool not found: install it (python -m pip install esptool) "
             "or run this with PlatformIO's python")


def board_for_env(env_name):
    parser = configparser.ConfigParser(interpolation=None, strict=False)
    parser.read(os.path.join(ROOT, "platformio.ini"))
    section = "env:" + env_name
    if not parser.has_section(section):
        envs = [s[len("env:"):] for s in parser.sections() if s.startswith("env:")]
        sys.exit("unknown env %r, known: %s" % (env_name, ", ".join(envs)))
    board = parser.get(section, "board", fallback=None)
    if not board:
        sys.exit("env %r has no board= line" % env_name)
    with open(os.path.join(ROOT, "boards", board + ".json")) as handle:
        return board, json.load(handle)


def flash_size_mb(text):
    match = re.search(r"(\d+)\s*MB", text, re.IGNORECASE)
    return int(match.group(1)) if match else None


def serial_ports():
    if sys.platform == "darwin":
        patterns = ["/dev/tty.usbmodem*", "/dev/tty.usbserial*"]
    elif sys.platform.startswith("win"):
        patterns = []
    else:
        patterns = ["/dev/ttyACM*", "/dev/ttyUSB*"]
    ports = []
    for pattern in patterns:
        ports.extend(sorted(glob.glob(pattern)))
    if not ports and sys.platform.startswith("win"):
        try:
            from serial.tools import list_ports
            ports = [p.device for p in list_ports.comports()]
        except ImportError:
            ports = []
    return ports


def detect_flash_size_mb(command, port):
    result = subprocess.run(command + ["--chip", "esp32s3", "-p", port, "flash_id"],
                            capture_output=True, text=True)
    output = result.stdout + result.stderr
    # esptool v4 says "Detected flash size", some v5 builds just "Flash size"
    match = re.search(r"(?:Detected flash size|Flash size):\s*(\d+)\s*MB", output, re.IGNORECASE)
    size = int(match.group(1)) if match else None
    if size is None or result.returncode != 0:
        sys.exit("could not read the flash size from %s:\n%s" % (port, output.strip()))
    return size


def newest_image(env_name):
    pattern = os.path.join(ROOT, "build", "merged",
                           "DTT-Trainer_%s_*_webflash.bin" % env_name)
    images = glob.glob(pattern)
    if not images:
        sys.exit("no merged image for %r: build it first (pio run -e %s)" % (env_name, env_name))
    return max(images, key=os.path.getmtime)


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("-e", "--env", required=True, help="PlatformIO env, e.g. amoled-175")
    parser.add_argument("-p", "--port", help="serial port (default: the only one found)")
    parser.add_argument("--image", help="merged .bin (default: newest for the env)")
    parser.add_argument("--baud", type=int, default=460800)
    parser.add_argument("--dry-run", action="store_true", help="check the board, do not write")
    args = parser.parse_args()

    board, config = board_for_env(args.env)
    expected = flash_size_mb(config.get("upload", {}).get("flash_size", ""))
    if expected is None:
        sys.exit("board %r has no upload.flash_size" % board)

    port = args.port
    if not port:
        ports = serial_ports()
        if len(ports) != 1:
            sys.exit("pass -p PORT, found: %s" % (", ".join(ports) or "none"))
        port = ports[0]

    image = args.image or newest_image(args.env)
    command = esptool_base()

    actual = detect_flash_size_mb(command, port)
    print("[flash] %s on %s: board says %d MB flash, chip has %d MB"
          % (args.env, port, expected, actual))
    if actual != expected:
        sys.exit("[flash] REFUSED: %r is built for a %d MB board, but this chip has %d MB.\n"
                 "        Pick the matching env (amoled-132 = 8 MB, amoled-175 = 16 MB)."
                 % (args.env, expected, actual))

    print("[flash] %s -> 0x0" % image)
    if args.dry_run:
        return
    result = subprocess.run(command + ["--chip", "esp32s3", "-p", port, "-b", str(args.baud),
                                       "write_flash", "0x0", image])
    sys.exit(result.returncode)


if __name__ == "__main__":
    main()
