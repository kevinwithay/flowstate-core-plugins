# SQUISH

FlowState.Core's character compressor. FET speed, an opto-style release and harmonics on top —
the one to reach for when a part needs attitude rather than just control.

![SQUISH](SQUISH_UI.png)

## What it does

Five controls and a switchboard:

- **Input** drives the circuit. This is the compression amount and the colour at the same time.
- **Output** is makeup. Match the bypassed level and you are judging tone, not loudness.
- **Attack** — left is faster and keeps transients in check; right lets them through for punch.
- **Release** — left is tighter, right is looser and more natural (and can pump).
- **Ratio** — 1:1 through 20:1, plus **NUKE** for when the point is the point.
- **Ratio / OPTO** — opto swaps the fixed release for a program-dependent curve: quick at first,
  then slow. More musical on vocals and bass.
- **Detector** — HP (86 Hz) and Bell (6 kHz) filter what the detector hears, not the audio.
- **Audio** — HP (80 Hz) rolls the low end out of the signal; DIST 2 and DIST 3 add second or third
  harmonic saturation.
- **Link** — stereo linking of the detector.
- **Mix** — parallel blend, for punch without a second track.

Gain reduction is metered across 16 segments, with THD 1 % / 3 % indicators beside it.

## Build

Requires CMake 3.22+, Xcode command line tools, and JUCE 8. Clone JUCE into `JUCE/` at the repo
root (gitignored) or pass `-DJUCE_PATH=/path/to/JUCE`.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 10
```

## Install

```sh
./scripts/install_mac.sh
```

Installs AU + VST3 into `~/Library/Audio/Plug-Ins/`, removes the earlier build of this compressor
from under its old name, refreshes the component registrar and runs `auval`.

## Verification

```sh
./build/SQUISHPreview SQUISH_UI.png
```

Feeds a tone through the compressor, checks gain reduction is happening, the output is finite and
audible, and renders the faceplate to a PNG.

## Notes

- This plug-in keeps its own hardware-style skin — cream faceplate, red LEDs, fluted knobs — rather
  than the ink-and-acid look of SNIPSNIP and BANGBANG. It is a piece of gear, not a meter.
- The app icon follows the family (acid diamond with a squeezed bar), so it is recognisable in a
  plug-in list.
- Supersedes the earlier build released as *Stressor*; the DSP is the same engine and its
  parameters and presets carry over.
