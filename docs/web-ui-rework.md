# Web UI design rules

A person opening the trainer should be able to tell where they are, what the
device will do next, and how to stop a running game. Use these rules for new
work and when reviewing changes to the SvelteKit interface.

## Give each decision one home

| Destination | Task | Path |
| --- | --- | --- |
| Play | Choose a session and control it | Mode → Level → Review → Start game → Stop game |
| Game settings | Define the rules used across sessions | Levels & ladder → Progression & ending → Return to Play |
| Settings | Maintain the device | Device, Network or System → relevant page |

Keep all three destinations visible. Below 64rem use a bottom bar with icons
and text. At 64rem and above use the left sidebar. Highlight the parent area
on nested routes. Put account and logout in Settings on phones and at the
foot of the desktop sidebar. Respect the device's feature and permission flags.

Use links for destinations, including the two shareable Game settings views
(`/game` and `/game?section=progression`). Use buttons for commands and
in-page steps. Use one page heading, then task-specific headings. Keep
technical details below the action they support.

## Make the next action predictable

- **Play.** Show readiness before starting. Keep zeroing separate from Start.
  A choice changes the selection. Only a step button moves the user forward
  or back. Allow direct jumps to any step and keep selections when revisiting.
  Move focus to the current step. Keep timing and rest in Pacing settings.
- **Review.** Show mode, starting band, timing, rep target when applicable
  and progression. A preset applies the saved device settings and opens
  Review. Starting still requires an explicit tap. With no sensor, explain
  the blocked action beside Start. When all four slots are occupied, identify
  the last preset before offering Replace preset. Each saved setup also offers a
  delete button beside the apply target; deleting compacts the remaining slots.
- **Live session.** Prioritize depth, goal and Stop. Keep Stop available
  immediately on entry. Starting a game switches the page to the top of the
  live session. Reset peak clears one measurement and leaves the session
  running. Keep diagnostics secondary and setup out of the way.
- **Game settings.** Count and width rebuild the ladder on the device.
  Explain this near the controls. Put the range summary and millimetre chart
  together. Show both directions side by side, then automatic advancement,
  ending and the completion message. Return to Play never starts a session.
- **Feedback.** Keep validation beside its field. Explain disabled actions
  with a recovery step. Distinguish a requested device change from a confirmed
  result. Keep transient messages clear of navigation. Reserve confirmations
  for consequential actions such as power down.

## Use a consistent visual hierarchy

| Element | Rule |
| --- | --- |
| Layout | Cap task cards at 64rem. Use 16px internal spacing and 8–12px gaps between related controls. Stack on narrow screens. |
| Actions | Give the current task one filled primary action. Name its result, such as Choose level. Keep Back and optional actions quieter. |
| Selections | Use labelled choices for short, exclusive sets. Show a check and border with `aria-pressed`. Use a toggle for an independent on/off setting and a bounded stepper for numbers. |
| Navigation | Mark the current destination or step with a line, tinted surface and `aria-current`. Keep keyboard focus distinct from selection. |
| Colour | Use warm dark surfaces, soft text and muted rose accents. Reserve bright red for Stop and errors. Pair every status colour with words or a symbol. |
| Measurements | Keep units beside values, use tabular digits, and align ranges in a dedicated column. Never rely on chart colour alone. |
| Access | Maintain at least 44 × 44 CSS px touch targets, visible focus, wrapping labels and reduced-motion support. Check normal text at 4.5:1 contrast or better. |

## Review before shipping

Run `npm run check` and `npm run build` in `interface/`. Run
`test/browser/run.sh` from the repository root for the mock device in WebKit.

At 390 × 844 and 1280 × 900 verify navigation, keyboard focus, wizard
backtracking, preset restoration, start and stop, ladder edits, direction
selection and Settings deep links. Check that the first action and Stop clear
fixed navigation. Also review missing-sensor, full-preset and reconnect states
when touching those paths. Mock checks cannot verify physical sensor readings
or hardware outputs.
