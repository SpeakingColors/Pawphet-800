**Test build.** Pawphet-800 is a free and open source polyphonic analog style synth (VST3 plus standalone app) from Studio 87. It has not been tuned by ear yet and the installers have not been tried on real machines, so please report anything odd.

**New in 0.1.7:** on Linux there is now one file to double click, `linux/Pawphet-800-Setup`. It installs the plugin, the app and the manual, also for DAWs from Flathub, without a password. No sound changes.

What is in the zip:
- Windows: `Pawphet-800-Setup.exe` (installs the VST3 and the standalone app, with an uninstaller)
- macOS: `Pawphet-800-macOS.pkg` (VST3, standalone app and an "Uninstall Pawphet-800" app)
- Linux: a Flatpak extension for Flatpak DAWs and a plain `.vst3` tarball for native DAWs
- `Pawphet-800-manual.pdf`: the manual with a visual tour of every control
- `INSTALL.txt` with install and remove steps, and `SHA256SUMS`

Good to know:
- Works fully offline. No telemetry, nothing is ever sent anywhere.
- Windows and macOS installers are not signed or notarized, so your system may show a warning the first time (INSTALL.txt says what to click).
- Not in yet: pitch bend, mod wheel, MIDI learn. Saved presets stay on your computer when you uninstall unless you choose to delete them.
- 8 to 256 voices, 6 voice modes, 4 oscillator layers, arpeggiator, sequencer, 55 factory sounds and 6 user banks (A is factory, B to G are yours).
