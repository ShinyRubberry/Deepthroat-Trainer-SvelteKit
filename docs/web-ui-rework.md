# Web UI rework — flat navigation and finger-sized pages

Status: implemented. Applies the interaction principles of the on-device panel
rework to the browser UI: shallow navigation, finger-sized targets and advanced
options tucked away, without copying the round panel's look or menu.

## Why

The panel rework made every action a visible, finger-sized control and kept the
menu shallow: one primary destination per view, subpages one level down. The web
UI still had a two-level expandable sidebar, nested submenus and long pages of
small controls.

## Decisions

- **Clear three-area side menu.** The side menu has one large row per area:
  `Play` (start and manage a game), `Game modes` (manage the level ladder, bands
  and how the game is played) and `Settings` (all device settings, including more
  than the panel's own settings menu). No expandable submenus.
- **Phone-first full-screen menu.** On a phone the menu opens from the hamburger
  as a full-screen sheet with a visible close button. On desktop the same list
  stays as a persistent sidebar.
- **Settings hub and section tabs.** `Settings` opens a hub of large rows grouped
  as Device (`/setup`: calibration, display, sensor, panel animations/colours,
  shock output), Network (WiFi, Connections, Ethernet) and System (Status,
  Metrics, Core Dump, Update, Users). Sections with several subpages show a
  horizontally scrollable row of finger-sized tabs directly under the sticky page
  title. Existing URLs and deep links stay unchanged; feature flags still hide
  unavailable tabs, and the row is hidden when only one tab is available.
- **First page shows the wizard instead of the live game when idle.** While no
  game runs `Play` (`/trainer`) shows the sensor-ready row, notices and a
  three-step in-page wizard: `1. Style` (Hold / Reps), `2. Level`
  (free play or a level tile with its band), `3. Start` (review, save preset,
  one large Start game). Saved presets sit at the top and jump straight to
  Start. While a game runs the wizard is replaced by the live ring and stats,
  running summary and one large Stop game button. The sensor-ready row shows
  Set zero here while idle and Reset peak while a game runs; a link goes to Game
  settings.
- **Whole-game presets on the device.** `Save current setup` stores the complete
  game recipe (style, hold time, rep target, break, auto-advance, level order,
  auto-end, praise, all ten level bands and the starting level) as one compact
  JSON string plus a name in four device settings slots
  (`game_preset_count`, `game_presetN_name`, `game_presetN_data`). Tapping a
  preset writes all game settings and the goal level in one go, so it survives a
  phone change, browser or flash. Presets are saved from Play; the legacy
  ladder-only preset UI was removed to reduce complexity.
- **Advanced configuration lives in Game settings.** `Game settings` (`/game`)
  is deliberately only the complex page, renamed from Game modes: `Levels & ladder` (number of levels and band width rebuild the ladder and chart
  immediately) and `Progression & ending`. Pacing moved to Play as a
  collapsed `Advanced settings` card (hold time, rep options); the mode tiles
  live only in wizard step 1. Manual per-level band editing and the separate ladder
  builder controls (band count, first-band depth, build button) are removed; the
  ladder is always levels × width from depth 0. No start/stop controls or level-picking buttons are on
  this page.
- **Current look kept.** The daisyUI light/dark theme and existing page logic
  stay; no panel-style dark round skin. All pages share the new navigation, tabs
  and touch rules.

## Verification

- `npm run check` and `npm run build` in `interface/`.
- `test/browser/run.sh` drives the mock device at phone (390x844) and desktop
  (1280x900): three-area menu, full-screen mobile sheet and close button,
  Settings hub rows, WiFi section tabs and deep links, Play idle wizard with
  preset save/load, start/stop swap, Game settings style tiles and level
  stepper, Device display/sensor/shock cards. Host tests and the contract cover
  the new device preset fields.
- Host tests and the contract are untouched.
