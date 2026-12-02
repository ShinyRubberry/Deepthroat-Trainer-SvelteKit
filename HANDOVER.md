# DTT-Trainer — start prompt for a new chat

Copy everything between the rules into the new chat.

---

Continue the **DTT-Trainer** project.

Repo `/root/dtt-trainer`, GitHub `ortlof/Deepthroat-Trainer-SvelteKit` (push with `/usr/local/bin/dtt-gh`).
Target: LilyGo T-RGB (ESP32-S3, 480x480 round LCD), ESP32-SvelteKit firmware plus a SvelteKit web UI.

**Load the skill first: `skill_view(name='t-rgb-round-display-firmware')`.** It carries the whole
hard-won procedure — flashing, the serial console, the PSRAM canvas, the "draw once" guard trap, the
fx/palette coupling, and the traps below. Do not guess at any of it.

Running firmware is **0.36.0**, flashed and on the board.

**Flashing — Basti's standing rule: always over serial, and reset over serial. Never OTA.**

```
scp build/merged/*_webflash.bin daoloth:/tmp/fw.bin
ssh daoloth '/home/hastur/esptool-venv/bin/esptool --port /dev/ttyACM1 --chip esp32s3 \
  --before default-reset --after hard-reset write-flash 0x0 /tmp/fw.bin'
```

The serial box is **daoloth**, port **`/dev/ttyACM1`** (it has been ACM0 before — check with
`ls /dev/ttyACM*`). A stale reader holding the port fails the flash with "multiple access on port?".

**Debug instruments — a serial console inside the firmware.** Use these before reasoning about the
code, and especially before asking Basti to look at anything:

| command | what it does |
|---|---|
| `s` | one line of live state |
| `m` | press the menu chip |
| `n` | start/stop a session |
| `d <mm>` / `d off` | inject a bench depth, so the whole sample chain runs with nothing in front of the sensor |
| `f x y w h` | crop of the panel as base64 RGB565 |

Decode a crop with `v = lo | hi<<8`, then 5/6/5. A crop of the panel's own pixels is the only
reliable way to see what it is drawing.

**Traps that have cost real time here:**

- **A phone video cannot resolve this panel's artifacts.** A 6-second 1080p clip gave 2797 distinct
  colours in a patch that holds three. Crop over the serial instead.
- **Do not trust a `vision_analyze` description of a small screen.** It has invented details twice
  (a yellow dot this hardware does not have).
- **The board is often off the network** — weak radio, around -80 dBm, flaky. The serial path is the
  reliable one; an offline board looks exactly like a brick and is not one.
- **A bench depth needs a goal level.** `lastGoalLevel` is only auto-set in rep mode, so in normal
  mode an injected depth has no band to hold in and nothing happens:
  `POST /rest/trainerState {"goal_level": N}` first.
- **Restore any settings you change for a test.** They are the operator's values.

**Board state as left:** `colour_track=#212121`, `colour_accent=#00b4f0`, `hold_seconds=3`,
`goal_level=1`, session stopped, injection off.

**Open items:**

1. **Verify the hold countdown on the glass.** Start a session and hold: the big middle number
   should count seconds down while the unit line under it reads `HOLD` instead of `mm`. Pixel
   counts showed the number changing but could not prove which one it was.
2. **Optional:** set `colour_track` to `#000000` and trigger an animation, to prove `fc11d1c`
   independently — the fx ripple now derives its dim alternate from the accent instead of borrowing
   the track colour, which was what made it look striped on a black track.
3. **`6a730ce` is committed locally and not pushed** — needs a fresh 6-digit code.

---
