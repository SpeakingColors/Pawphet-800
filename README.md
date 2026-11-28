# Pawphet-800

Free, open source, cat-themed polyphonic analog-style synth (VST3), in the spirit of the Pro-800 / Prophet-600. Part of the Studio 87 cat plugin suite.

![design](docs/design.png)

## Status
Design and sound prototype. The real plugin (C++ / JUCE) is not built yet.
- `mockup/`: interactive single-file mockup (open in a browser; audio is the reference engine).
- `reference/engine.js`: the reference sound engine the C++ core must match.
- `reference/presets.js`: 55 factory presets, leveled to peak at -6 dBFS.
- `reference/tests/`: level, aliasing, sync and voice-mode tests (`node reference/tests/modetest.js`).

## Features (mockup v1.3)
- 8 to 256 voices (default 32), 999 program slots
- Two oscillators with band-limited hard sync, poly mod, noise, 4x oversampling by default
- Voice modes: Poly, Mono, Legato, Unison, Stack (2x, 4x, 8x), Chord
- Oscillator layers: up to 4 detuned or octave copies of each oscillator in every voice (8 oscillators per voice), switched live without clicks
- Analog character: per-voice drift, soft oscillator edges, saturation in the ladder filter
- 53 demos built from melody grids (lead, pluck, arp, bass, brass, hoover, stab, keys, acid, chords), picked by preset genre
- Arpeggiator, sequencer, hold, animated cat eyes, live scope, stereo clip meter

## Rules
No telemetry or data collection, ever. Offline installers only.

Nothing here has been judged by ear in a DAW yet; numbers are from offline tests.
