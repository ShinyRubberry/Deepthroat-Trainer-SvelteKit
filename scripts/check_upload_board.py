"""Refuse a `pio run -t upload` when the connected board is not the one the env
builds for.

The check is the same one scripts/flash.py does: the env's board JSON says the
flash size (8 MB for the AMOLED-1.32, 16 MB for the AMOLED-1.75), and the chip
is asked for its real size right before the upload. The merged images and the
firmware boot check cover the same mistake, this one covers `-t upload`.
"""

import os
import sys

Import("env")

sys.path.append(os.path.join(env.subst("$PROJECT_DIR"), "scripts"))
import flash as flasher


def check_upload_board(target, source, env):
    env_name = env.get("PIOENV", "")
    board, config = flasher.board_for_env(env_name)
    expected = flasher.flash_size_mb(config.get("upload", {}).get("flash_size", ""))
    if expected is None:
        raise RuntimeError("board %r of env %r has no upload.flash_size" % (board, env_name))

    port = env.subst("$UPLOAD_PORT")
    if not port:
        ports = flasher.serial_ports()
        if len(ports) != 1:
            raise RuntimeError("pass upload_port=PORT, found: %s" % (", ".join(ports) or "none"))
        port = ports[0]

    actual = flasher.detect_flash_size_mb(flasher.esptool_base(), port)
    if actual != expected:
        raise RuntimeError(
            "wrong firmware for this board: env %r is built for %d MB flash, but the chip on %s has %d MB. "
            "Refusing to upload - build with the matching env (amoled-132 = 8 MB, amoled-175 = 16 MB)."
            % (env_name, expected, port, actual)
        )
    print("[board] %s on %s: %d MB flash, matches env %s" % (board, port, actual, env_name))


env.AddPreAction("upload", check_upload_board)
