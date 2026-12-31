---
name: meter-reed-2-3-implementation
description: Implement the agreed Meter-Reed-ESP32C3 firmware 2.3.0 specification in this repository. Use when an AI agent opens this repository to continue, audit, implement, test, or document the 2.3.0 work.
---

# Meter-Reed 2.3.0 — Agent Skill

## Mission

Implement the agreed specification in [docs/FIRMWARE_2.3.0_SPEC.md](../../../docs/FIRMWARE_2.3.0_SPEC.md). Treat that document as the requirements source of truth. The task is implementation, not merely summarization or rewriting the plan.

## Start here — mandatory

1. Read the full `docs/FIRMWARE_2.3.0_SPEC.md`.
2. Read the root `README.md`, `CHANGELOG.md` (if present), `platformio.ini`, and the current implementation of:
   - `src/main.cpp`
   - `src/storage.cpp` and headers
   - CYD display/Touch files
   - Web UI files
   - `src/mqtt_ha.cpp`
   - all configuration headers and existing tests.
3. Inspect the actual branch, current PR, and git status before editing. The intended branch is `feature/firmware-2.3.0`; intended PR is #7.
4. Inspect `shaman7/BMS-CYD` Touch implementation and its PlatformIO settings before porting. Reuse the proven implementation; adapt orientation for Meter-Reed rotation=3.
5. Build a verified map of current architecture and pin assignments. Do not infer missing facts.

## Non-negotiable project rules

- Preserve working 2.2.2 behavior. Avoid broad rewrites and unnecessary dependency changes.
- Never push directly to `main`; work only on a feature branch and through PR #7 (or a clearly explained replacement branch if the original is unavailable).
- Never merge the PR without the user's explicit approval.
- Do not claim a feature, build, test, or hardware verification unless actually performed.
- Do not invent source files, APIs, pin assignments, board variants, calibration constants, MQTT topics, or HA unique IDs.
- Keep shared logic platform-independent. Compile TFT/Touch only for CYD.
- User's final board is ESP32-C3 Mini without TFT; current development/test board is CYD ESP32-2432S028R.
- The exact C3 Mini variant is not confirmed. Treat unknown pin assignments as unavailable until the physical board/schematic is identified.
- The Meter-Reed CYD display profile is ILI9341_2, 320x240, TFT_eSPI, rotation=3, invertDisplay(true), TFT pins 13/14/15/2, backlight GPIO21 (5 kHz, 8-bit, LEDC channel 7), Reed GPIO22 active LOW, BOOT GPIO0. Touch pins: CS33, IRQ36, MOSI32, MISO39, CLK25. Do not substitute BMS-CYD orientation; only port its Touch driver/calibration/filtering and adapt coordinates.
- Preserve the NVS fix where empty optional MQTT strings remove keys correctly.
- Never apply 5V directly to ESP32 GPIO. Relays/inductive loads require drivers; ADC requires voltage-range protection; DS18B20 needs proper pull-up.

## Execution approach

Work in small, reviewable increments and commits. Recommended order:

1. Audit architecture, environments, source files, pin maps, MQTT/HA, and current PR.
2. Correct GPIO documentation so uncertain facts are explicitly marked.
3. Implement CYD Touch and TFT menu/status screen.
4. Implement safe manual meter correction (adjust total only; never synthesize pulses) and persisted display settings: brightness, 180-degree rotation, themes STANDARD/GREEN/AMBER/MONO, dimming/timeout, home-screen return, digit size, reset.
5. Implement responsive Russian Web UI and synchronize settings.
6. Implement GPIO Manager foundation, profile validation, safe output defaults, DS18B20, Digital Input, Relay.
7. Extend MQTT/HA Discovery without duplicate entities or gratuitous topic/unique_id changes.
8. Update README, GPIO profiles, and changelog to describe only what is actually implemented.
9. Build both PlatformIO environments where toolchain/dependencies permit; run tests and report exact outcomes.

## Required progress reporting

After each logical stage, report:
- files changed and why;
- behavior implemented;
- commit SHA and branch/PR link;
- tests/builds actually run and exact result;
- remaining risks and unverified hardware behavior.

At completion, distinguish clearly:
- implemented;
- compiled;
- software-tested;
- tested on CYD hardware;
- tested on ESP32-C3 Mini hardware;
- not tested / blocked.

Do not stop after creating documentation. Continue into code implementation unless blocked by missing hardware facts or unavailable tools. If blocked, explain the exact blocker and complete independent work that can safely proceed.
