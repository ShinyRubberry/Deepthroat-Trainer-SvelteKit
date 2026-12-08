# DTT-Trainer — start prompt for a new chat

Copy everything between the rules into the new chat.

---

Continue the **DTT-Trainer** project.

Repo `/root/dtt-trainer`, GitHub `ortlof/Deepthroat-Trainer-SvelteKit` (push with `/usr/local/bin/dtt-gh`).
Target: Waveshare ESP32-S3-Touch-LCD-1.85 (SKU 28514, touch), 360x360 ST77916 over QSPI, ESP32-SvelteKit firmware plus a SvelteKit web UI.
The LilyGo T-RGB board is retired and frozen on branch `t-rgb-legacy` (tag `t-rgb-0.41.0`).

**Load the skill first: `skill_view(name='t-rgb-round-display-firmware')`** (the T-RGB half of it is now history). It carries the whole
hard-won procedure — flashing, the serial console, the PSRAM canvas, the "draw once" guard trap, the
fx/palette coupling, the crop-verification recipe, and the traps below. Do not guess at any of it.

Running firmware is **0.39.0**, flashed over serial and verified on the glass.

**Two rules that are the operator's, and both are now in the code:**

- **The rest between reps never ends the run.** `repBreak.exhaust()` stops the countdown and latches
  the rest off until the depth leaves the rest zone and comes back. Only the reps end a set.
- **The panel centre is baked in at 245/250** (`TRAINER_PANEL_CENTRE_X/Y` in `TrainerConfig.h`). The
  layout and the touch frame read that constant; the settings field of the same name is a record for
  the web page and moves nothing. A different window needs a rebuild, not the setup page.

**Panel design as it stands (Basti's, settled 2 Dec 2026):**

- The big middle number is **the clock whenever a clock runs** — the hold countdown with `HOLD` under
  it, the rest countdown with `BREAK n` — and the depth at all other times.
- The small 9 pt line under it is **the depth line**: `<depth> mm` in free play, and
  `<depth> mm  hold <target> mm for <n>s: <pct>%` with a goal. The session clock gave that spot up
  (the web Trainer page still shows the session time).
- `docs/panel-layout.svg` is the drawing of it.

**Flashing — Basti's standing rule: always over serial, and reset over serial. Never OTA.**

```
scp build/merged/*_webflash.bin daoloth:/tmp/fw.bin
ssh daoloth '/home/hastur/esptool-venv/bin/esptool --port /dev/ttyACM1 --chip esp32s3 \
  --before default-reset --after hard-reset write-flash 0x0 /tmp/fw.bin'
```

The serial box is **daoloth**, port **`/dev/ttyACM1`** (it has been ACM0 before — check with
`ls /dev/ttyACM*`). A stale reader holding the port fails the flash with "multiple access on port?".

**Debug instruments — a serial console inside the firmware, and its host ends.**

| command | what it does |
|---|---|
| `s` | one line of live state |
| `m` | press the menu chip |
| `n` | start/stop a session |
| `d <mm>` / `d off` | inject a bench depth, so the whole sample chain runs with nothing in front of the sensor |
| `f x y w h` | crop of the panel as base64 RGB565 |

```
scripts/serial-console.py schedule "2:d 12" --hold 300    # one open port, commands on a clock
scripts/serial-console.py --crop 140 150 200 125 > crop.b64
scripts/crop-decode.py crop.bin 200 125 crop.png 3        # PNG + colour census
```

The panel also answers over the network when it has an address: `GET /rest/frame?x=&y=&w=&h=` is the
same crop as raw RGB565 (240x240 max), and it is faster than the serial for a crop.

**Traps that have cost real time here:**

- **Opening `/dev/ttyACM*` resets the board.** The ESP32-S3's USB-serial-JTAG reads the host's line
  handling at open as a reset, and holding DTR/RTS low does not prevent it: measured, uptime fell to
  11-14 s on every connect, while a run whose helper died on its own arguments (port never opened)
  left the board at 111 s and climbing. So one port open = one reset, then the board stays up: a
  bench state that must outlive a test (an injected depth, a running session) needs **one connection
  that stays open** — that is what `serial-console.py schedule` is for. Proven: the depth held 12 mm
  for 75 s while the port stayed open.
- **Wait for the console to answer before you send anything.** The console is polled by the trainer
  task, which starts well after the bootloader, so a command sent inside the boot gap is read by
  nobody and lost. The helper polls `s` until the reply contains `state level=`.
- **A phone video cannot resolve this panel's artifacts.** A 6-second 1080p clip gave 2797 distinct
  colours in a patch that holds three. Crop the panel's own pixels instead.
- **Do not trust a `vision_analyze` description of a small screen.** Read the crop as pixels: an ink
  bitmap at half resolution (one `#` per 2x2 px) is ~40 lines and settles what a glyph is. That is
  how the hold countdown was proven — 10, 6 and 2 at 9.64 s, 5.12 s and 1.48 s left.
- **The unit line's colour says which line it is.** `HOLD` / `BREAK n` are white (`COL_TEXT`), the
  plain `mm` is `COL_DIM`. A middle crop whose census holds only `0xFFFF` and background is a
  countdown, not a depth.
- **The board is often off the network** — weak radio, around -80 dBm, flaky. A reset usually rejoins,
  but never assume it: an offline board looks exactly like a brick and is not one.
- **A bench depth needs a goal level.** `lastGoalLevel` is only auto-set in rep mode, so in normal
  mode an injected depth has no band to hold in and nothing happens:
  `POST /rest/trainerState {"goal_level": N}` first. A rep-mode run may also auto-advance the level
  past the band, which ends the hold on its own — put `goal_level` back afterwards.
- **Set `hold_seconds` high for a measurement** (10 s gives a window to crop into), then restore it.
- **Restore every setting a test touches.** They are the operator's values, and so are the palette,
  the panel centre and the mode. Read them from `/rest/trainerSettings` rather than trusting a note —
  this note's own values have gone stale twice.

**Board state as left (read from the device, 2 Dec 2026):** firmware 0.39.0, `colour_accent=#4400ff`,
`colour_track=#262626`, `colour_zone=#00ff00`, `hold_seconds=3`, `break_seconds=10`,
`break_depth_mm=40`, `play_mode=1` (count reps), `reps_target=2`, `level_count=5`,
`panel_centre_x=245`, `panel_centre_y=250` (both baked into the firmware now), `goal_level=1`,
session stopped, injection off. The ladder was rebuilt: level 3 is 30-45 mm, not the 42-63 mm an
earlier note claimed — read the bands from `/rest/trainerSettings` before driving a hold.

**Open items:**

1. **Six commits are committed locally and not pushed** — `6a730ce` (the hold countdown on the big
   number), `fab6bf9` (the depth line), `d03ca32` (handover), `0a45a3f` (the console helper reports a
   taken port), `fe44270` (the 40-line bounce buffer), `ec25e6c` (the rest rule and the baked centre).
   A push needs a fresh 6-digit code from Basti.
2. **The straight line across the panel is not settled.** It is not a drawing fault: the framebuffer
   is clean when it is on the glass, and the whole frame is recomposed every frame. It looks like the
   RGB panel's vertical-blanking refill starving, so `TRAINER_TFT_BOUNCE_LINES` went 20 -> 40 and
   that build is on the board. **Basti has not looked at it since.** If it is still there, the next
   knobs are the pixel clock (8 -> 6 MHz) and the per-frame canvas-to-panel copy (the loop flushes
   460 kB ten times a second whether or not anything changed). His eyes are the only instrument for
   this one.
3. **Proven on the glass:** the hold countdown (10, 6, 2 at 9.64, 5.12, 1.48 s left), the depth line
   (`12 mm hold 5 mm for 3.0s: 20%`), the rest frame (`BREAK 16`, `5 mm  rep 1/3`, the rest running
   out), the rest rule surviving the run, and the layout shift of the baked centre (+4 px in x).
4. **Optional:** set `colour_track` to `#000000` and trigger an animation, to prove `fc11d1c`
   independently — the fx ripple derives its dim alternate from the accent instead of borrowing the
   track colour, which was what made it look striped on a black track.
5. **Worth building:** console commands that set the goal level and fire an effect, so a hold and an
   animation can be driven with no network at all.

---
