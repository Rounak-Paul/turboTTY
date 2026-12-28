# turboTTY

A pseudo-3D racing game that runs in any Unix terminal, from a truecolor emulator down to a
monochrome serial console. Written in C11 on plain POSIX: no ncurses, no assets, one executable.

## Build and play

```sh
cmake -S . -B build
cmake --build build
./bin/turbotty
```

Requires CMake 3.10+ and a C11 compiler. On Linux the binary is linked statically when a static libc
is installed; on macOS it depends only on `libSystem`.

| CMake option | Default | Effect |
| --- | --- | --- |
| `TURBOTTY_STATIC` | `ON` | Link statically where possible |
| `TURBOTTY_TESTS` | `ON` | Build the tests, run with `ctest --test-dir build` |
| `TURBOTTY_SANITIZE` | `OFF` | Address and undefined behaviour sanitizers |

## Game

- **Championship**: five tracks, eight cars, points per finish
- **Single race**: any track, three rival levels
- **Time trial**: alone against your best lap

| Action | Keys |
| --- | --- |
| Steer | Left / Right, A / D |
| Throttle | Up, W |
| Brake | Down, S |
| Nitro | Space, N |
| Pause | P, Esc, Q |

Most terminals do not report key releases, so the throttle is automatic there and a steering key stays
active while it repeats. Terminals with the kitty keyboard protocol get full held-key control.

Following a rival closely refills nitro three times faster. Arrow signs mark bends that need a lift.

## Options

```
--color=MODE  auto, mono, 16, 256 or true
--blocks=MODE auto, half (1x2 pixels per cell), quad (2x2) or sextant (2x3)
--ascii       do not use Unicode block characters
--fps=N       frame rate from 5 to 120
--bell        ring the terminal bell on race events
```

The terminal must be at least 60x20. Colors, Unicode and block characters are detected from
`TERM`, `TERM_PROGRAM`, `COLORTERM`, `NO_COLOR` and the locale. Sextants are the sharpest, but the
terminal or its font must support them. Fonts and icons are embedded in the executable. Best times are stored in `$XDG_DATA_HOME/turbotty/records`, by default
`~/.local/share/turbotty/records`.

## License

Apache License 2.0, see [LICENSE](LICENSE).
