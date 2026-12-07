# Pawphet-800

Free, open source, cat-themed polyphonic analog-style synth (VST3 and standalone) in the spirit of the Pro-800 and Prophet-600 poly synths. Part of the Studio 87 cat plugin suite.

![Pawphet-800](docs/screenshot.png)

## Download
See the [Releases](https://github.com/SpeakingColors/Pawphet-800/releases) page: one zip with the Windows installer, the macOS installer, Linux packages, the PDF manual and install steps. Everything works offline. Releases are test builds until they are checked on real machines.

## Features
- 8 to 256 voices (default 32), two oscillators per voice with band-limited hard sync, Poly Mod, in-tune FM in both directions (B to A and A to B, plus classic expo FM), noise, 2x or 4x oversampling
- 24 dB ladder filter, two envelopes, LFO (6 shapes, free, sync or retrigger)
- MOD page: LFO 2, mod envelope, pitch bend, mod wheel, aftertouch and an 8-slot mod matrix (10 sources, 16 destinations), with quick routes
- Voice modes: Poly, Mono, Legato, Unison, Stack (2x to 16x) and Chord
- Stack up to 32 voices per note and up to 8 oscillator layers per voice (512 oscillators per note at most), octave and sub layers, per-voice drift
- Arpeggiator, step sequencer, hold
- FX page: drive trio, 8-band EQ (dynamic and saturation per band), opto leveller, chorus, delay (5 types), reverb (6 types, shimmer, Lexicat hall), OTT, multiband compressor and an always-on lookahead limiter (-0.3 dB ceiling). Module presets and 16 rack presets, plus your own (save, rename, delete); a module you changed shows Custom (unsaved). Delay: SYNC or FREE time, up to 4 bars, clear echoes on note, beat or bars. Effects are saved with each sound. Values are starting points, not tuned by ear yet.
- Pulse width mod (LFO) knobs on both oscillators.
- 1105 factory sounds in banks A to J (all checked to sound different), 4 user banks K to N, favorites, search over every bank, program numbers 1 to 1280 on the keypad.
- Export and import: save one sound or a whole bank as a small .json file (EXPORT SOUND, EXPORT BANK in the preset browser) and load it back with IMPORT into a user bank K to N. The plugin and the playable page use the same files.
- Resizable window, hover help on every control, stereo output meter in dB

## Folders
- `src/`, `include/pawphet/`: the plugin (JUCE) and the sound engine (plain C++17)
- `reference/`: the browser reference engine and its tests, `tools/parity.js` compares the C++ engine with it
- `mockup/`: the interactive single-file mockup (open in a browser)
- `docs/`: screenshot, manual text, interface tour pictures, web page
- `packaging/`, `.github/workflows/`: installers and the release build

## Build
`cmake -S . -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build` (JUCE is fetched by CMake). Offline engine tools build without JUCE.

## Honest status
Nothing here has been judged by ear in a DAW yet; the numbers come from offline tests. The installers have not been tried on real machines.

## Rules
No telemetry or data collection, ever. Offline installers only. Licence: AGPL-3.0-or-later. Not affiliated with any synth maker; the names of classic synths only describe the style.
Support the project: [ko-fi.com/studio87](https://ko-fi.com/studio87).
