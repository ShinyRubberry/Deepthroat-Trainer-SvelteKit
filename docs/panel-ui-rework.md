# Panel UI rework — finger-sized menu

Status: implemented in this worktree (hardware visual/touch smoke still to do). Target: Waveshare ESP32-S3-Touch-AMOLED-1.32
(466×466 round CO5300, ~33.5 mm, ~353 ppi, about 13.9 px/mm).

## Why

The panel is the size of a small smartwatch, and the current controls are sized like
a phone list: 50 px menu rows (~3.6 mm), a 132×40 menu chip (~2.9 mm), and hidden
long-press actions (1.5 s zero, a hint that says long-press closes but does not).
Calibration draws "HOLD STILL" into a buffer that is never painted.

The rework makes every action a visible, finger-sized control, removes hidden
gestures, and organises the menu as a shallow smartwatch flow: a tile home, one
level of drill-in pages, and a consistent BACK.

## Decisions

- **Scope**: every panel control — gauge menu button, menu pages, calibration,
  gauge tap action. Gauge visual design stays; internal spacing changes only to make
  room for the larger menu button.
- **Tap-only primary input**, no long-press actions anywhere. Zero reference moves to
  an explicit `SET ZERO` row; calibration uses explicit `CAPTURE` / `FINISH` / `BACK`.
- **Swipes are optional shortcuts** (secondary, never gesture-only): horizontal
  swipe left/right turns pages where a page has more than one; swipe right on a
  subpage is `BACK`. Every subpage has a visible `BACK`.
- **Menu structure**: Home is `SETTINGS` (top), `PLAY` (middle), X close icon
  (bottom). `PLAY` opens the play page (MODE, LEVEL, START). `SETTINGS` holds `WI-FI`
  (live Wi-Fi info page) and `CALIBRATE` (choice: `SET ZERO` / calibration guide).
- **Menu works during a session**: the menu button opens Home at any time. While a
  game runs, the middle row becomes a red `CANCEL` button that stops the session and
  returns to the gauge. SETTINGS → WI-FI stays viewable; calibration/zero/level/mode
  changes stay refused during a play with `PLAYING - <name> LOCKED`.
- **Gauge**: IP/RSSI footer leaves the gauge (kept in web UI and serial console;
  Wi-Fi info lives in SETTINGS → WI-FI). Missing sensor becomes a prominent gauge
  warning. The game view stays the hero: the menu button is a quiet 84×84 circular
  burger button in the bottom gap (110×110 touch target), dark track fill and dim
  glyph, no bright accent.
- **Feedback**: pressed highlight while the finger is down, disabled dim state,
  notices drawn as a visible banner on every page (including calibration).
- **Typography/assets**: existing fonts only — FreeSansBold24pt7b at scale 1
  (34 px cap) for big button/tile labels, FreeSansBold12pt7b for values/sub-labels,
  FreeSans9pt7b for small copy. Simple drawn shapes only for −, + and the menu
  button label; no new icon or audio assets.
- **No audio/haptic** (the board has no haptic motor; ES8311 audio is unimplemented).
- **REST menu hook is kept** as a bench test hook (not a product API), extended with
  named action IDs and a published `menu_page`. The web UI does not use it.

## Geometry

Panel centre is (233, 233). Every tappable control fits inside a safe circle of
radius **220 px** around the centre (13 px inside the glass edge). Touch targets are
rectangles (point-in-rect hit testing); anything outside a target — including the
gaps — is a miss.

Target floors:

- Primary controls ≥ **110 px** tall and (where rectangular tiles) ≥ 110 px wide.
- Secondary controls (e.g. `BACK`) ≥ 90 px in both dimensions.
- Gap between targets ≥ **16 px**.

Icon-only navigation: one 84×84 circle (110×110 touch target) at bottom centre
(centre (0, +152)) on every page — burger on the gauge, X for CLOSE on Home, left
arrow for BACK on subpages. Same position, size and hit target everywhere, so the
button under the thumb never moves. Primary action button 300×110 stadium at top
centre (centre dy −131), the same width as a row, on Play and the calibration
guide. All text is centred by its actual ink bounds, so labels sit optically centred
vertically in every button.

### Page layouts

Coordinates are offsets from panel centre in px (dx, dy); sizes are width×height.

| Page | Control | Size | Centre / box | Label / value |
|---|---|---|---|---|
| Gauge | menu button | 84×84 circle (110×110 touch) | centre (0, +152) | drawn burger glyph |
| Home | SETTINGS | 300×110 | centre (0, −100) | Bold24 `SETTINGS` (241 px in 300 px) |
| Home | PLAY / CANCEL | 300×110 | centre (0, +26) | Bold24 `PLAY` normally; red-filled `CANCEL` during a session |
| Home | CLOSE (nav icon) | 84×84 circle (110×110 touch) | centre (0, +152) | drawn X icon; leaves menu to gauge |
| Subpage | BACK (nav icon) | 84×84 circle (110×110 touch) | centre (0, +152) | drawn left-arrow icon; returns one page |
| Play | START | 300×110 stadium | centre (0, −131) | Bold24 `START`, accent-filled primary |
| Play | MODE | 176×110 | centre (−96, +10) | Bold24 `MODE`, Bold12 value `HOLD GOAL` / `COUNT REPS` |
| Play | LEVEL | 176×110 | centre (+96, +10) | Bold24 `LEVEL`, Bold12 value `LEVEL n` / `FREE PLAY` |
| Level | − zone | 130×110 | centre (−143, 0) | drawn minus glyph |
| Level | + zone | 130×110 | centre (+143, 0) | drawn plus glyph |
| Level | value | middle 156 wide | centre (0, 0) | `LEVEL` caption + value: `FREE` or `1..10` (number at Bold24 scale 2) |
| Settings | WI-FI | 300×110 | centre (0, −100) | Bold24 `WI-FI` |
| Settings | CALIBRATE | 300×110 | centre (0, +26) | Bold24 `CALIBRATE` (272 px in 300 px) |
| Wi-Fi | SETUP MODE / STOP SETUP | 240×90 secondary pill | centre (0, +36) | toggles the setup hotspot when the fallback AP is not already up |
| Wi-Fi | lines | content inside | above the pill, top to bottom | live status/SSID/IP/signal or setup hotspot details |
| Calibrate | SET ZERO | 300×110 | centre (0, −100) | Bold24 `SET ZERO` (237 px) |
| Calibrate | CALIBRATE (guide) | 300×110 | centre (0, +26) | Bold24 `CALIBRATE`, Bold12 caption `TWO POINTS` |
| Guide | primary action | 300×110 stadium | centre (0, −131) | `CAPTURE` when stable (steps 0/1), `FINISH` at step 2 |

Home, Settings and Calibration choice share the exact same skeleton: two 300×110 rows
at centres −100 and +26 above the bottom icon button. Play puts the shared 300×110
primary at the top, its two 176×110 option tiles in the middle and the bottom nav
below. Level's two stepper zones match the 110 px row height. The bottom button is
the same spot, size and glyph box on every page: burger (gauge), X (Home close),
left arrow (back).

Home order top to bottom: `SETTINGS`, `PLAY` (or `CANCEL` during a session), then the
bottom X close icon.

## Page behaviour

### Gauge (no menu page, `menu_page = 0`)

- Taps on the gauge outside the menu button are misses (they only wake the sensor
  and display). Sessions start via the menu's PLAY -> START and stop via CANCEL.
- Menu button tap toggles the menu, including while a session is active (the session
  keeps running behind the menu until cancelled; `CANCEL` on Home stops it).
- Starting a game from any source (panel PLAY → START, web or console) closes the menu
  or calibration guide and switches the panel to the gauge.
- Gauge content is re-spaced upward to keep the game view clear of the button band
  (drawn button top dy +120). PEAK header stays at the top (dy −143); battery moves
  into the top row left of PEAK inside the ring (body left edge dx −90). Footer
  removed.
- Missing sensor: show a prominent warning in the gauge's centre (`NO SENSOR` in
  the large font, replacing the numeric readout/level content) instead of relying
  on the footer. Existing session behaviour unchanged.
- Notices show as a high-contrast banner for 2.5 s (same shared notice buffer).
- Long-press anywhere no longer zeroes the scale.

### No-internet setup screen

- Shown on the idle start screen (gauge, menu closed, no session) while the station is
  disconnected and the setup hotspot is up.
- Shows `NO INTERNET`, the hotspot name and password from the AP settings, and the
  address to open (`192.168.4.1`).
- Bottom-centre X / `CLOSE` dismisses it back to the gauge for this disconnected
  stretch. A later reconnect resets the dismissal, so the next disconnect shows it again.
- Opening the menu or starting a session takes precedence; the setup help returns on
  the gauge when the menu closes.

### Home (`menu_page = 1`)

- Idle: `PLAY` → Play page; middle row. `SETTINGS` → Settings page. X `CLOSE` →
  closes menu to gauge.
- Session active: middle row becomes red-filled `CANCEL`; tapping it stops the
  session immediately and closes the menu to the gauge (banner `session cancelled`).
  `SETTINGS` still opens (Wi-Fi view), X still closes back to the game.
- Swipe right on home does nothing (no parent page).

### Play (`menu_page = 2`)

- Opens from Home `PLAY` while idle.
- Top arrow `BACK` → Home; swipe right → Home.
- `MODE` tap toggles play mode in place (`HOLD GOAL` ↔ `COUNT REPS`), same settings
  write as the old PLAY row; stays on Play page; value updates immediately.
- `LEVEL` tap opens Level page.
- `START` starts a session and closes the menu so the gauge shows the running
  session; it is the only start path on the panel.
- Values reflect live state/settings (`menuMode`, goal level/level count).
- Session-active guard: MODE/LEVEL/START refuse with `PLAYING - <name> LOCKED` if a
  session was started externally while this page is open.

### Level (`menu_page = 3`)

- Opens from Play `LEVEL`.
- `−` / `+` zones step the goal level through stops 0 (free play), 1..levelCount,
  wrapping at both ends (existing `menuLevelStep`); change is applied immediately to
  `goal_level`, same as before. Display: `LEVEL` caption, value `FREE` or number
  `1..10`.
- `BACK` → Play (level changes already applied stay). Swipe right → Play.
- No long-press auto-repeat, no scrolling.

### Settings (`menu_page = 4`)

- Opens from Home `SETTINGS`.
- `WI-FI` → Wi-Fi page (allowed during a session).
- `CALIBRATE` → Calibration choice page when idle; dimmed and refused with
  `PLAYING - CALIBRATE LOCKED` while a session runs.
- `BACK` → Home. Swipe right → Home.

### Wi-Fi (`menu_page = 5`)

- Opens from Settings `WI-FI`.
- `SETUP MODE` / `STOP SETUP` secondary pill above the back button when not on the
  fallback AP (disconnected with AP up). Tapping it toggles the setup hotspot by
  setting the AP provision mode to always (on) or when-disconnected (off). It leaves
  the saved station networks and the current station connection alone.
- Live lines, refreshed with the snapshot:
  - Status: `CONNECTED` or `SETUP AP` (Bold24 scale 1; both fit the disc width).
  - SSID: station SSID when connected; AP SSID when exposed by the stack in AP mode,
    otherwise omit the line. Truncate to fit the line, never overflow the circle.
  - Setup AP up: the page shows the start-screen setup help — hotspot name, hotspot
    password and the address to open. This works for both the disconnected fallback AP
    and setup mode enabled alongside a station connection, and stays available after
    the start-screen notice has been closed.
  - IP address: `WiFi.localIP()` when connected, `WiFi.softAPIP()` for the setup AP.
  - Signal when connected: `<n> dBm` plus quality word — `GOOD` (≥ −60 dBm, zone
    colour), `FAIR` (−61..−75, goal colour), `WEAK` (≤ −76, warn colour). Omitted in
    AP mode.
- `BACK` / swipe right → Settings.
- Missing sensor is not repeated here; it is the gauge warning.

### Calibration choice (`menu_page = 6`)

- Opens from Settings `CALIBRATE`.
- `SET ZERO` runs the existing single-point re-zero (`zeroReference()`) immediately
  and stays on the page. Success banner `zero set at N mm`; failure banner (no
  usable distance) as `zero needs a valid distance`. No settings write on failure.
- `CALIBRATE` / `TWO POINTS` opens the calibration guide.
- `BACK` → Settings. Swipe right → Settings.

### Calibration guide (`menu_page = 7`)

- Opens from Calibration choice `CALIBRATE`; owns the panel like today's guide.
- `BACK` (or swipe right): cancels the guide (existing `cancelCalibration`, no
  settings written) and returns to the Calibration choice page.
- Step 0 (`PUT HEAD AT 0`) and step 1 (`HEAD AT FULL`; compact headings so Bold24 fits
  the disc width): heading, small instruction/captured-zero line, live range reading
  (Bold24 scale 1), stability line `READY` / `MOVING...`, and bottom primary button
  `CAPTURE`.
  - `CAPTURE` is enabled only when `calStable`. While not stable it is dimmed; a tap
    on it does not capture and shows the banner `HOLD STILL`.
  - A refused travel capture shows the banner `TRAVEL N mm - RETRY` (fixes the
    existing never-drawn notice bug) and returns to the zero step as today.
- Step 2 (done): `CALIBRATED` and the existing `0 at N mm`, `full at N mm`,
  `travel N mm` summary; bottom button `FINISH` (always enabled); `FINISH` returns
  to the Settings page. Step 0/1 acceptance writes the same settings as today.

## Touch, swipes, press feedback

- `TrainerTouch` removes long-press events and 1500 ms timing. Events become `tap`,
  `swipeLeft`, `swipeRight` (plus `none`).
- A press is classified on release from down/up positions: horizontal travel
  ≥ 40 px with |dx| > 1.5·|dy| within 800 ms is a swipe (right for +dx, left for
  −dx); otherwise it is a tap at the release position. Vertical movement alone is
  ignored (no action). Taps keep priority near button edges only by hit testing;
  swipes do not activate buttons.
- All page hit testing is rectangle-based against the layout constants, in pure
  host-tested code. Gaps and the area outside controls are misses.
- Swipe right = `BACK` on every subpage. Swipe left/right page turning is supported
  by the navigation model for future multi-page views; currently every view is one
  page, so no page dots or extra paging controls are shown.
- Press feedback: while the finger is down, the control under it (if any) renders a
  pressed state. The trainer task puts live `pressed`/x/y into the screen snapshot
  (new snapshot fields); display refresh stays 10 Hz, so feedback can lag up to one
  frame. Releasing outside the control cancels without firing.
- Disabled controls (`CAPTURE` when moving) render dimmed and ignore taps.

## State, snapshot, and REST contract

Screen snapshot additions:

- menu page state (`MenuPage` value; maps 1:1 to published `menu_page`),
- live pressed flag + x/y (for highlight),
- Wi-Fi page values (status mode, SSID, IP, signal dBm/quality) computed in
  `buildSnapshot()` from the Wi-Fi stack, kept in plain buffers,
- existing mode/level/calibration fields reused.

Published state (`schema/trainer.json`, `TrainerStateService`, generated TS types):

- `menu_open` (settable bool) and a new `menu_press` transient command with named
  action IDs, clamp widened from −1..10 to −1..15. Presses only act on the current
  page; unknown/not-on-page actions do nothing and are cleared like today.
- New read-only `menu_page` number: 0 gauge/closed, 1 home, 2 play, 3 level,
  4 settings, 5 wifi, 6 calibration choice, 7 calibration guide.
- `menu_locked` is removed: the menu is never locked now. During a session the Home
  middle row is CANCEL and action `HOME_PLAY` (0) cancels the session (otherwise it
  opens Play); calibration/zero/level/mode actions still refuse with a locked banner.

`menu_press` IDs (constants shared by firmware, tests, script):

| ID | Action |
|---|---|
| 0 | `HOME_PLAY` |
| 1 | `HOME_SETTINGS` |
| 2 | `HOME_CLOSE` |
| 3 | `PLAY_MODE` |
| 4 | `PLAY_LEVEL` |
| 5 | `PLAY_START` |
| 6 | `BACK` |
| 7 | `LEVEL_MINUS` |
| 8 | `LEVEL_PLUS` |
| 9 | `CAL_CAPTURE` (kept from old capture id) |
| 10 | `MENU_BUTTON` (kept from old chip id) |
| 11 | `SETTINGS_WIFI` |
| 12 | `SETTINGS_CALIBRATION` |
| 13 | `CAL_SET_ZERO` |
| 14 | `CAL_FULL` |
| 15 | `WIFI_SETUP` |

Old row meanings (1 LEVEL, 2 CALIBRATE) shift; the web UI does not use `menu_press`.
Update `scripts/menu-check.py`, `test/browser/mock-device.mjs` (menu fields reset),
host tests, and the README touch table/UI copy to match the new flow. `zero` REST
command and serial console keep working; `zeroReference()` is now also called by
`CAL_SET_ZERO`.

## Files likely touched

- `src/TrainerTouch.h/.cpp` — swipe classification, remove long press.
- `src/trainer_math.h` (or a small menu helper header) — layout constants, hit
  testing, stepper/action mapping, swipe classifier; host-tested.
- `src/main.cpp` — menu page state/actions, touch dispatch, snapshot inputs,
  Wi-Fi snapshot values, zero/calibration wiring, remove long-press zero.
- `src/TrainerScreen.h`, `src/TrainerScreenBuilder.h` — new snapshot fields.
- `src/TrainerDisplay.cpp` (maybe `.h`) — new menu page rendering, gauge re-layout,
  pressed/disabled states, banner notices.
- `src/TrainerConsole.h` — only if menu press hook/ids need updating.
- `src/TrainerStateService.h`, `schema/trainer.json`,
  `interface/src/lib/trainer/types.generated.ts` — menu_press/menu_page fields.
- `scripts/menu-check.py`, `test/browser/mock-device.mjs`, `test/host/*`, `README.md`
  (touch table/UI copy), `GLOSSARY.md` (already updated).

## Verification

- Host tests (`test/host/run.sh`): pure layout/hit-test tests (every control inside
  radius 220; targets meet floors/gaps; taps hit and gaps miss; page actions map to
  the right state/settings writes), stepper wrap, swipe vs tap classifier, snapshot
  builder/`menu_page` mapping, command decoding for new IDs, contract check.
- Firmware build (`pio run -e amoled-132` or the usual build host) succeeds.
- On-device: updated `scripts/menu-check.py` walks Home → Play → Mode toggle → Level
  stepper → Back → Settings → Wi-Fi → Calibration choice → Set zero/back → Close, and
  checks lock during a session. Panel crops via `scripts/ui-preview.py` / serial
  `f` / `/rest/frame` verify layout, text fit, pressed highlight, calibration banner,
  and the gauge with the big menu button.
- Manual touch smoke on hardware: every control tap, swipe right back, no
  accidental start/stop from swipes, CAPTURE disabled while moving.

## Out of scope

- Web UI panel menu controls or new web pages (Wi-Fi info stays available there as
  before).
- Brightness/dim/other settings on the panel (web-only settings unchanged).
- Audio/haptic feedback; new fonts or icon assets.
- Gauge visual restyle beyond spacing, battery relocation, footer removal, sensor
  warning and the larger menu button.
- Future multi-page home tiles (the pager hook exists; no second page now).
