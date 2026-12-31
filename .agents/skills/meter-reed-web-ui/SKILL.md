---
name: meter-reed-web-ui
description: Use whenever creating, editing, debugging, reviewing, previewing, packaging, or documenting the Meter-Reed web interface, its HTML/CSS/JavaScript sources, standalone browser Preview, or ESP32 embedded web assets.
---

# Meter-Reed Web UI — Agent Skill

## Activation — mandatory
Load and follow this skill whenever a task involves any of the following:
- Web UI pages, layout, styling, JavaScript, browser behavior, or mobile responsiveness.
- Local/offline Preview or DEMO/mock mode.
- Embedding HTML/CSS/JS into ESP32 firmware.
- Web asset generation, `web_index.h`, `embed_web.py`, PlatformIO build hooks, or Web UI documentation.
- Changes to Web API integration, UI settings, diagnostics, or device controls.

Do not wait for the user to name this skill. If the task touches the Web UI, this skill is relevant and must be applied automatically.

## Read first
1. Read `docs/WEB_UI_PREVIEW_SPEC.md`.
2. Read root `AGENTS.md` and the Firmware 2.3.0 specification.
3. Inspect the current branch, working tree, `platformio.ini`, Web server implementation, API routes, and generated-resource include path before editing.
4. Inspect the reference pattern in `shaman7/BLE-Amazfit-MQTT` where useful, but adapt it to Meter-Reed's actual architecture. Do not copy blindly.

## Source-of-truth rule
- Editable UI source files are HTML, CSS, and JavaScript under the repository's established Web source directory.
- Preview HTML and C++ firmware resource/header are generated artifacts.
- Never hand-edit generated files.
- Never maintain separate hand-written Preview and firmware UIs.

## Required behavior
- Generate a self-contained local Preview and the C++ resource from the same source files.
- Preview must work by opening the generated HTML directly in a browser; no server, CDN, network, npm, or companion assets.
- Use mock/demo device state only when running as standalone Preview. Make all write/reboot actions simulated or disabled in Preview.
- Do not show a DEMO panel/marker in the normal ESP32-connected UI.
- On ESP32, use the existing API contract and preserve routes, methods, JSON fields, response formats, and current behavior.
- Keep CYD-only controls conditional; do not expose TFT settings on ESP32-C3.

## Generator and build integration
- Use a deterministic Python generator; prefer Python standard library.
- Fail loudly on missing inputs or generation errors. A failed generation must fail the firmware build, never silently reuse stale output.
- Integrate generation before compilation for every relevant PlatformIO environment.
- Preserve UTF-8 and safely encode arbitrary HTML into C++ (choose a collision-safe raw-string delimiter or robust alternative).
- Document a manual generation command.
- Do not introduce unnecessary dependencies or alter unrelated build configuration.

## Safety and compatibility
- Never invent API routes or payloads. Inspect the current implementation first.
- Do not send real device commands from standalone Preview.
- Do not change MQTT topics, HA unique IDs, pulse counting, NVS semantics, or GPIO assignments as part of Web UI packaging.
- Do not expose secrets or credentials in Preview fixtures or generated files.
- Keep the actual embedded page lightweight and compatible with the ESP32 web server.

## Verification
Run and report only checks actually performed:
- generator execution and repeatability;
- standalone Preview inspection;
- JavaScript syntax check if Node.js is available;
- generated header sanity/compile;
- PlatformIO builds for `cyd` and `esp32c3`, if available.
Distinguish implementation, compilation, software testing, and hardware verification. Never claim a test passed if it was not run.

## Git workflow
Use `feature/firmware-2.3.0` and PR #7. Never push to `main` or merge without explicit user approval. Make small, reviewable commits and report changed paths, commit SHA, and PR URL.
