# Glossary

The words this project uses for its own ideas. Use these names in code, docs and
commits; the terms below are load-bearing, not decoration.

## The measurement

| Term | Meaning |
| --- | --- |
| **range** | The distance the VL53L4CD reports, in millimetres, measured from the sensor. Rejected samples carry `range status 4`. |
| **zero reference** | The range at which depth counts as zero. Set by the `zero` command at the current distance. |
| **calibration** | The two-point fit (`zero` and full travel) that turns a range into a depth. Lives in the calibration flow, not the session. |
| **depth** | `reference - (range + calibration)`, in millimetres: how far the body is past the reference plane. Smoothed by an EMA before the session sees it. |
| **peak** | The deepest depth reached in the current session. Reset by `reset_peak`. |

## The run

| Term | Meaning |
| --- | --- |
| **session** | One run: time, average depth, deep seconds, holds, peak. Started and stopped by the user or by the auto-end rule. |
| **hold** | Staying inside the goal's band for the configured hold time. A hold is counted once per entry. |
| **level** | A numbered band from the level list. `0` means free play. |
| **band** | The depth range of one level: from its low edge to the next level's low edge. |
| **goal** | The active level and its band. Depths above the band's top do not count. |
| **rep** | One completed hold, counted in rep mode. The depth must return below the release depth before the next rep can count. |
| **break** | The rest after a rep, timed while the depth sits at or below the break depth. It does not end the run. |
| **set** | A run of reps towards the rep target. A finished set does not end the session. |
| **peak marker**, **goal marker** | The two ticks on the panel's ring gauge. |

## The board

| Term | Meaning |
| --- | --- |
| **panel** | The round AMOLED and everything drawn on it. |
| **screen** | The value a display module draws: a snapshot, not the live state. |
| **effect** | A short animation on the panel, such as a counted rep or a finished set. Started by the trainer, or by a client for testing. |
| **menu button** | The small circular burger control at the bottom of the gauge that opens the menu, including during a session (where Home offers CANCEL). |
| **menu page** | One view inside the menu: home, play, level, settings, wifi, calibration, calibration guide. |
| **tile** | A tappable card on a menu page. It opens another page or toggles a value. |
| **swipe** | A horizontal finger movement: left or right turns pages where there is more than one, right on a subpage goes back. A shortcut only, never the only way to reach a page. |
| **BACK** | The left-arrow icon button that leaves a subpage for the page it came from. |
| **CLOSE** | The X icon button that leaves the menu and returns to the gauge. |
| **bench depth** | A depth injected over the serial console in place of the sensor, so a session can be driven with no board. |

## Consequences and outputs

| Term | Meaning |
| --- | --- |
| **consequence** | A semantic action requested of the trainer: `warn`, `punish`, `reward` or `stop`. The domain keeps the intensity and duration levels; an output maps them to what its device does. |
| **output** | A delivery backend for consequences, such as the 433 MHz shock collars. An output owns its targets and its device-specific command mapping. |
| **surface** | A software interface that triggers or observes consequences, such as REST, MQTT, WebSocket or the panel. |
| **output target** | One addressable thing an output can deliver to, such as a verified collar. A target has at most one role in the current game setup. |
| **role** | The part a target plays in the current game setup: pain, pleasure or both. Owned by the game setup, not device configuration; an unassigned target is off and never targeted by role requests. |

## The shock output

| Term | Meaning |
| --- | --- |
| **collar** | One shock receiver the trainer can address: a label, the transmitter ID of the remote it is paired with, and its channel (CH1–CH3). Two collars may share an ID on different channels. |
| **remote** | The handheld transmitter paired to a collar. The trainer clones it; only its 16-bit transmitter ID is copied. |
| **transmitter ID** | The 16-bit ID of a handheld remote, carried in every frame it sends. A board remote gets a random transmitter ID from the board; a cloned remote uses the original remote's ID. |
| **channel** | Which receiver a command addresses on a remote's ID: CH1, CH2 or CH3. |
| **verified** | A collar that has answered a Test sound. Only verified collars are targeted by role requests. |
| **manual action** | A single-tap command issued from the live session strip: Shock (Pain/Both shock at the current punishment level), Warning (Pain/Both beep, no level), or Pleasure (Pleasure/Both vibrate at the global maximum). |
| **punishment level** | The persisted intensity for Shock, adjusted in the live strip with −10 / −5 / +5 / +10 steps and always clamped to the global intensity cap. Pleasure does not use it. |
| **learn** | Reading a paired collar's remote ID and channel by listening for one press of its handheld remote. Needs a receiver module on the RX pin. |
| **pair** | Teaching a collar to answer the trainer's transmitter ID instead of its original remote, using the collar's own pairing sequence and a pairing signal. Replaces the collar's previous remote. |

## The AI director

| Term | Meaning |
| --- | --- |
| **AI director** | The on-device heuristic that owns the goal, deadline, warnings and consequences while AI mode is active. It reads only the current session's timings and outcomes, with bounded randomness, and resets on every Start. |
| **AI mode** | A play mode alongside Hold and Reps in which the AI director sets the goals instead of the user or auto-advance. |
| **cruelty** | The one 1–5 dial that scales the AI director's pressure: warning time, deadline tightness, adaptation target, and the size of its shocks and rewards. The stored shock caps stay the hard ceiling. |
| **AI goal** | One level band, goal type, hold duration and deadline set by the AI director. It is bounded by the feasibility floors: hold at least 2 s, deadline at least hold + 4 s, and deadline no lower than the player's demonstrated time minus a bounded margin. |
| **goal type** | What kind of hold an AI goal asks for: **Climb** (the next deeper band), **Hold** (a longer sustained hold), **Quick** (a short hold with a tighter deadline), **Deep** (the deepest band reached this session). |
| **phase** | Where the AI run is: **Climb** (clean run, one level per hit), **Push** (after a fault, repeat the failed goal type at the same level until hit; the hold eases 20 % after every third miss), or **Top** (top level, rotating the four goal types with no immediate repeat). |
| **push** | The phase after a fault. The level never steps back; the director repeats the failed goal until the player hits it. |
| **deadline** | The time limit of an AI goal. Expiry is always a mistake. |
| **fault** | A chargeable failure during an AI goal: timeout always, and beyond the grace windows leaving the band mid-hold or failing to start, only when the AI director chooses to charge it. |
| **grace** | The window of brief excursions or slow starts that never count as a fault. |
| **warning** | A notice shown before a deadline or fault fires; it states the pending consequence. It never vibrates. |
| **heat** | The AI director's escalation state: the current shock severity step, one step higher per charged fault (max 5), capped by the shock caps. Each heat step adds 2 % and 30 ms to a shock (4 % + (cruelty − 1) % + 2 % × heat; 80 ms + 30 ms × (cruelty − 1) + 30 ms × heat). Whether a completed goal cools or resets it is the AI director's decision, scaled by cruelty with a small random chance. |
| **reward** | The vibrate command plus praise notice for an on-time goal; vibrate size scales with the time margin and stays inside the shock caps. |

## The network

| Term | Meaning |
| --- | --- |
| **party** | Several trainers on one LAN sharing holds and reps, with one elected AP. |
| **roster** | The peers a trainer currently sees in party mode. |
| **event** | A `trainer` WebSocket message carrying live state. |

## Firmware updates

| Term | Meaning |
| --- | --- |
| **release** | A GitHub release on the project's release repository: a tag matching `APP_VERSION`, release notes, and the built images for both boards. Created by hand; publishing it starts the build pipeline. |
| **OTA image** | The application-only binary for one board: what an update downloads and writes into the inactive app slot. |
| **webflash image** | The merged bootloader, partition table and application for USB serial or ESP Web Tools. First flashing and development only, never an update. |
| **update** | An admin-triggered replacement of the running firmware with the OTA image of a newer stable release, downloaded from GitHub and applied over HTTPS. Blocked during a session and without adequate power. |
| **serial flash** | Writing a webflash image over USB during development and for recovery. |

## The seams we are adding

| Term | Meaning | Interface lives in |
| --- | --- | --- |
| **TrainerSession** | The module that owns the run's rules and ordering: start/stop, holds, reps, breaks, levels, auto-advance, peak and the last-session summary. It composes the tested maths in `trainer_math.h`; it does not reimplement it. | `src/TrainerSession.h` |
| **TrainingConfig** | The narrow view of settings the session needs: level lows, level count, hold time, play mode, rep target, break depth, release depth, auto-advance. Built from `TrainerSettings` in one place. | `src/TrainerSession.h` |
| **Sample** | One tick's input: the smoothed depth and the clock. Range, filtering and the zero reference stay outside. | `src/TrainerSession.h` |
| **Command** | A typed intent (`Start`, `Stop`, `ResetPeak`, `SetGoal`). The existing REST flags are translated into it; the session never reads JSON or the state object. Play mode and the rep target are settings, and arrive through `TrainingConfig`. | `src/TrainerSession.h` |
| **SessionEvent** | What happened during a tick (`Started`, `HoldCounted`, `RepCounted`, `SetDone`, `Ended`, `Notice`), returned as a small ordered batch. The loop turns these into notices, panel effects and party pushes. | `src/TrainerSession.h` |
| **SessionView** | The training facts the rest of the firmware reads: active, seconds, average, deep seconds, holds, peak, play mode, rep count, break, rep target, armed, hold state, level, goal. Presentation (`gauge`, `levelName`, footer) stays out. | `src/TrainerSession.h` |
