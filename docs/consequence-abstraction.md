# Consequence abstraction

Status: implemented. Decision record:
`docs/adr/0001-consequence-output-surface.md`. Vocabulary:
`GLOSSARY.md` (`consequence`, `output`, `surface`, `output target`, `role`).

## The model

```
surface (REST, future MQTT/WebSocket/panel)
        |
        v
consequence::Service  -- owns kinds, roles, caps, rate limit, fan-out, stop-all
        |
        +--> consequence::Output  "shock" -> TrainerShock -> 433 MHz collars
        +--> consequence::Output  future hardware
        |
        +--> consequence::Listener  observers (future MQTT events, logs)
```

The domain keeps the levels: a request carries a kind (`warn`, `punish`,
`reward`, `stop`), role, intensity and duration. The service clamps intensity
and duration to the central envelope and applies the minimum gap before any
output sees the request. An output maps that normalized consequence to its
device: the shock output maps `warn` to sound, `punish` to shock, `reward` to
vibrate, and `stop` to the zero-intensity terminator.

## Files and ownership

| File | Owns |
| --- | --- |
| `src/TrainerConsequence.h` | Pure-C++ `Kind`, `Role`, `Request`, `Output`, `Listener`, `Service`. No Arduino dependency; tested on the host. |
| `src/TrainerShockOutput.h` | The only shock-specific consequence code: collars as targets, role lookup, kind-to-`shock::Cmd` mapping, pairing signal. |
| `src/main.cpp` | Wiring: register the output, map settings into the envelope, translate REST and the AI director into service calls. |
| `test/host/test_consequence.cpp` | Host tests for caps, role fan-out, rate limit, refusals, stop-all and listener phases. |

Current limits to preserve when extending:

- The central envelope is currently populated from `shock_enabled`,
  `shock_max_intensity`, `shock_max_duration_ms` and `shock_min_gap_ms`.
  A second output with its own caps needs a generic settings layer, but the
  service API and callers do not change.
- The generic REST surface is `/rest/consequence` (status),
  `/rest/consequence/fire` and `/rest/consequence/stop`. `/rest/shock/*` is a
  compatibility adapter and must keep working.
- The UI still speaks the old shock endpoints and wording.
- No MQTT surface exists yet; the observer seam is `consequence::Listener`.

## Extending: add a hardware output

1. Implement `consequence::Output` in a new header (for example
   `src/TrainerFooOutput.h`):
   - `name()` returns a stable lowercase id used by explicit-target requests.
   - `collectTargets(Role, uint32_t *ids, size_t max)` returns the target IDs
     assigned to `pain` or `pleasure` (a `both` target answers either).
   - `deliver(ids, count, request, why, whySize)` translates the normalized
     consequence to the device and returns `0` or an HTTP-like refusal.
     It must not re-read user levels from the request or bypass the service.
   - `stop()` silences everything that output can drive.
2. Apply its settings in `refreshSettings()` in `main.cpp`, next to
   `shockOutput.applySettings(cfg())`.
3. Register it once in `setup()` with
   `consequenceService.addOutput(&fooOutput)`.
4. Do not call the output from `main.cpp` actions, the AI director or REST.
   Call `consequenceService.fireRole(...)` or
   `consequenceService.fireTargets(...)` instead.
5. Add a host test using a fake `Output` if the new logic is non-trivial; the
   existing `test_consequence.cpp` shows the pattern. Device-specific frame or
   protocol tests belong in their own host test.

## Extending: add a software surface

1. Call only `consequenceService.fireRole`, `fireTargets` or `stopAll` with the
   current clock (`millis()`).
2. To publish outcomes, implement `consequence::Listener` and register it with
   `consequenceService.addListener(...)`. Phases are `requested`, `delivered`
   and `rejected`; `output` names the output, or is empty for a service-level
   refusal.
3. Do not call any `Output` or `TrainerShock` directly. The service enforces
   the central enable flag, caps, rate limit and stop-all for every surface.
4. Keep transport parsing in the surface (JSON, MQTT payload, WebSocket frame)
   and pass normalized values into the service.

## Extending: add a consequence kind

1. Add the enum value in `TrainerConsequence.h` and update `kindName` /
   `kindFromName`.
2. Decide its normalization in `Service::normalize` (for example warning forces
   intensity to zero).
3. Map it in each `Output::deliver`. Unsupported outputs return a clear refusal
   rather than silently doing nothing.
4. Keep existing kinds' names and compatibility aliases (`shock` -> `punish`,
   `vibrate`/`pleasure` -> `reward`, `sound`/`beep` -> `warn`) working.

## Invariants

- One source of truth for caps, rate limiting and stop-all: the service.
- Outputs receive clamped values and may only be stricter.
- Roles are global target assignments owned by game setup, not device config.
- A role request fans out across every registered output with matching targets.
- The compatibility endpoints and generic endpoints must return the same
  refusals for the same condition.

## Verification

```
sh test/host/run.sh
pio run -e amoled-132
```

Host tests need no board. The firmware build proves the Arduino wiring and the
output adapter compile; bench testing is still required for real hardware.
