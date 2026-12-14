# BANGBANG

Flowstate Core's transient drum trigger. Replaces **HitDeck**.

It listens to the track it is on, detects drum hits from the input envelope, and fires a
sample on every hit — turning a boring recorded kick/snare/tom track into a sampled kit,
or layering a sample under the real drum.

![BANGBANG](BANGBANG_UI.png)

## How it works

A fast envelope follower and a slow background follower run over the input. The ratio between
them is the transient score: a drum hit makes the fast one jump while the slow one lags. When the
score crosses **Threshold** (and the input is above a -80 dBFS noise floor) a hit fires, with a
35 ms refractory gap so one hit cannot double-trigger.

Each hit starts the loaded sample from the top, scaled by the hit's velocity, and mixes it in
place of the dry signal.

## Controls

- **Threshold** — 0–100 %, mapping to a fast/slow ratio of 1.15× to 10.15×. Lower = more sensitive.
- **Mix** — dry input vs triggered sample. 100 % replaces the track.
- **Gain** — output trim (-24 … +12 dB).
- **Sample library** — the right-hand panel browses folders you add. Clicking a WAV/AIFF/FLAC
  loads it; the folder list is stored in the plugin state, and the chosen sample is restored with
  the session. With nothing loaded it plays a built-in synthesised hit.
- **Transient meter** — live score with the threshold tick.

## Build

Requires CMake 3.22+, Xcode command line tools and JUCE 8 (the CMakeLists reuses a local JUCE
checkout, or `-DJUCE_PATH=`).

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 10
```

## Install

```sh
./scripts/install_mac.sh
```

Copies the AU and VST3 into `~/Library/Audio/Plug-Ins/`, removes the old HitDeck bundles, and
runs `auval`. Builds land in `build/BANGBANG_artefacts/Release/`.

## Verification

```sh
./build/BANGBANGPreview BANGBANG_UI.png
```

Feeds a click train through the trigger and checks that hits are detected, the output is finite and
audible, and the editor renders. It also renders the faceplate to a PNG.

## Notes

- `HitDeck` detected transients but never published them to the display ring, so the waveform hit
  markers never appeared. BANGBANG pushes each hit (`samplePos`, `velocity`) as it is detected.
- The waveform used to stretch whatever history it had across the full width and count from zero,
  so markers drifted or vanished when the editor opened mid-session. It now shares the processor's
  absolute sample clock and draws into a fixed 2 second window, right-aligned.
- The sample is swapped under a spin lock with one generation of retirement, so the audio thread
  never reads a freed buffer.
- House identity: Flowstate Core ink/panel field, petrol cyan for the UI, the acid diamond for the
  mark, signal red reserved for clipping and the transient meter's over-threshold region.
