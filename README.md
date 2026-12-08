# Plugins by Gianluca Mastrantonio

Audio plugins (VST3, and AU on macOS) built with JUCE 9.0.6:
Burst, Grains, Impulses, Response, Accents, Arpeggio, Bands, Distortions, Echo, Glitches,
Fragments, Tape, Resonances, Returns, Sines, Spectrum, Terrain, Vowels, Wah.

- One folder per plugin (Impulses and Response share `impulses/`).
- Manuals: `manuali/<plugin>.pdf`, with the LaTeX source next to them.
- Ready-made builds for macOS (universal, 11 or later), Windows (64 bit) and Linux (64 bit)
  are produced by GitHub Actions (`.github/workflows/build.yml`) and attached to the Releases.
  Installation instructions: `ci/INSTALL.txt`.

Building by hand: `cmake -S <plugin> -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release`
(JUCE is downloaded automatically, or pass `-DJUCE_DIR=<path>`). On the Mac, `./compila_tutti.sh`
builds and installs everything.

JUCE is used under its Starter licence; the VST3 SDK is MIT licensed.
