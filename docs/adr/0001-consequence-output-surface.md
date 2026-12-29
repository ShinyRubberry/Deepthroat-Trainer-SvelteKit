# Consequences are a domain with outputs and surfaces

Status: accepted

Context: punishment, warnings, rewards and stop were wired directly from the AI
director, the live-session UI and REST into `TrainerShock`, which tied the game
logic to 433 MHz collars and made a second output or a software interface like
MQTT a rewrite. We decided to split consequences into three concepts: a domain
service owns semantic actions (`warn`, `punish`, `reward`, `stop`), roles, the
safety envelope and fan-out; an `Output` delivers a normalized consequence to
hardware and decides what it looks like on that device; a `Surface` triggers or
observes consequences through the domain service.

Considered options:

- **One generic plugin interface for both inputs and outputs** — rejected because
  a software surface (REST/MQTT/panel) is not a device that receives a
  consequence. Keeping them separate prevents a surface from bypassing caps.
- **Keep shock as the domain and rename endpoints** — rejected because roles,
  caps, rate limiting and fan-out would still live in shock-specific code.
- **Move intensity mapping into each output independently** — rejected because
  the stored levels and central safety envelope must stay consistent across
  outputs. Outputs receive already-clamped intensity and duration and may apply
  stricter hardware limits only.

Consequences:

- `src/TrainerConsequence.h` is the pure-C++ domain seam; host tests drive it
  without a board.
- `src/TrainerShockOutput.h` is the only code that calls `TrainerShock::fire()`
  for consequences. Pairing stays a shock-output setup operation.
- `/rest/shock/*` remains a compatibility adapter; `/rest/consequence/*` is the
  generic REST surface.
- The current generic envelope maps onto the existing `shock_*` settings. A
  second output will need its own settings and mapping, but no caller change.
- MQTT and other software surfaces are deferred; when added they must use the
  same service and listener seam, never an output directly.

See `docs/consequence-abstraction.md` for the extension recipe.
