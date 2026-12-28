# turboTTY context

C11 + POSIX, no dependencies. CMake builds static lib `turbotty_core` + `bin/turbotty`; tests go to `build/`.

## Layers (each depends only on those above it; `render` also reads `Capabilities`)
- `src/core`: `event` (synchronous observer bus, fixed slots), `clock`
- `src/platform`: `terminal` (raw mode, signals, suspend, I/O), `input` (bytes -> events), `capabilities` (env detection)
- `src/render`: `canvas` (1x2, 2x2 or 2x3 pixels per cell + text layer), `presenter` (quantize, diff, encode), `sprite`, `font`
- `src/game`: `track` (5 plans -> segments), `race` (simulation), `controls` (keys -> DriverInput), `records`, `championship`
- `src/view`: `road_view` (pseudo-3D), `hud`, `screens` (menus, results)
- `src/app/app.c`: scene state machine and main loop; `src/main.c`: options

## Invariants
- Units are metres and seconds. Fixed step 1/120 s; rendering is decoupled.
- `Car.progress` is the total distance, negative on the grid; `laps_completed` guards against recounting.
- Positive curvature bends right and drifts the player left by `CENTRIFUGAL * curve * v^2`.
- A track's last section returns to height 0; headings are normalized so the panorama loops.
- Demo races (menu background) use `bus = NULL`, so they never touch HUD or records.
- HUD subscribes before Records so record messages replace lap messages.
- 16-color mode uses only colors 0-7 as background (Linux console). `Canvas.coarse` = one pixel per cell.
- World drawing uses native pixels (`RoadPoint.scale`/`scale_y`, non-square pixels); HUD, screens and fonts use units (cell = 1x2).
- A cell shows two colors at most: `presenter.c` splits its pixels around the two most different ones.
- Sextants are auto-selected only for terminals that draw them natively (kitty, Ghostty, foot, WezTerm); Linux console gets half blocks.
- Embedded art: `font.c` (3x5 and bold 6x7), `sprite.c` (smoothed at draw time with Scale2x).
- Without key-release events: press windows + automatic throttle (`controls.c`).
- Exit must never block on a stalled terminal: `terminal_write` checks quit, `restore` discards queued output.

## Status
Verified on macOS arm64 (unit tests with ASan/UBSan, pty-driven sessions). Not yet built or run on Linux.
