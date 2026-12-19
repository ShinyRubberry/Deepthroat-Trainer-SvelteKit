# Product

<!-- impeccable:product-schema 1 -->

## Platform

web

## Users

People operating their DTT Trainer and configuring it for their sessions.
Phone and desktop are both fully supported. Phone takes priority when a
design tradeoff is necessary because most users are expected to use it.

## Product Purpose

DTT Trainer measures depth in millimetres and gives users live feedback
during a session. The browser interface lets users prepare, start, monitor
and stop sessions, and configure the device.

## Positioning

A time-of-flight sensor measures depth. The firmware shows live depth,
goal and peak on the board's display and streams session state to the web UI.

## Operating Context

Users access the device over Wi-Fi. Play handles session setup and live
control. Game settings handles level bands, progression and ending.
Settings handles device, network and system maintenance.

## Capabilities and Constraints

Users can choose Hold or Reps, select a starting level or Free play,
review pacing and progression, and explicitly start a session. Saved
presets restore device settings and open Review. A missing sensor blocks
Start. Keep Stop accessible during a session.

The ESP32 firmware serves the SvelteKit interface and exposes REST commands
and live state through WebSocket events. Preserve the separation between
session controls, game rules and device maintenance.

## Evidence on Hand

README.md documents hardware and capabilities. docs/web-ui-rework.md
records interaction rules. test/browser/scenario.mjs covers the main flows
against a mock device at phone and desktop sizes.

## Product Principles

- Make current device state and the next action clear.
- Keep session start explicit and Stop immediately accessible.
- Let users review and reuse setups without starting a session.
- Support the full workflow on phone and desktop.

## Accessibility & Inclusion

Preserve 44 × 44 CSS pixel touch targets, visible keyboard focus, readable
contrast, status indicators with text or symbols, and reduced motion support.
