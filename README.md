# Motivational Milestones (Geode mod)

Quick start:

1. Open `mod.json` and replace `yourname` in `id` and `developer`.
2. `logo.png` is included (336x336). Swap it for your own if you like.
3. Install the Geode CLI + SDK (see below), then run `geode build` here.
4. Copy the resulting `.geode` file into `<Geometry Dash>/geode/mods/`.

Or push this folder to GitHub: the included Actions workflow builds the
`.geode` for Windows, macOS and Android. Download it from the run's
"Build Output" artifact.

Windows setup:
- GD 2.2074 + Geode (geode-sdk.org)
- Visual Studio 2022 ("Desktop development with C++"), CMake 3.21+, Git
- Geode CLI (github.com/geode-sdk/cli/releases), then:
    geode config setup
    geode sdk install
    geode sdk install-binaries
  and open a NEW terminal.

Edit quotes in `src/Quotes.hpp`. Tweak thresholds, timings, scale and sound
constants at the top of `src/main.cpp`.

Sound: `resources/PopSFX.mp3` is bundled. If it doesn't play on your
platform, convert to .ogg (ffmpeg -i PopSFX.mp3 PopSFX.ogg) and change
CUSTOM_SOUND_FILE in main.cpp.

This code was written without compiling it. Spots that may need a tweak
after a Geode/GD update are tagged "VERSION RISK" in src/main.cpp.
