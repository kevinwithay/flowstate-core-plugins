# flowstate-core-plugins

The plug-in code for Flowstate Core's own products — the house plug-ins, as opposed to the
Flowstate Drumshots *programme* (Black Wan), which ships from its own repository with its own CI,
installers and releases.

```
flowstate-core-plugins/
├── SNIPSNIP/   mastering peak cutter — clip / limit / hybrid
├── BANGBANG/   transient drum trigger
└── Tools/      make_plugin_icon.py — house icon generator
```

Both plug-ins are JUCE 8, built as AU + VST3 + Standalone for macOS (arm64), and carry the
Flowstate Core house identity: ink/panel field, petrol cyan UI accent, the acid wave-cut diamond
as the mark, signal red reserved for clipping. Brand reference lives in the brain repo
(`Flowstate Core/Brand`).

| | SNIPSNIP | BANGBANG | SQUISH |
|---|---|---|---|
| AU | `FlSt / Snip` | `FlSt / BngB` | `FlSt / Sqsh` |
| Bundle ID | `com.flowstatedotcore.snipsnip` | `com.flowstatedotcore.bangbang` | `com.flowstatedotcore.squish` |
| Version | 1.0.0 | 0.1.0 | 1.0.0 |

## Build

JUCE is not vendored. Clone it into `JUCE/` at the repo root (gitignored), or pass
`-DJUCE_PATH=/path/to/JUCE`.

```sh
cd SNIPSNIP && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build -j 8
cd BANGBANG && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build -j 8
cd SQUISH   && cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build -j 8
```

Each project ships:

- `scripts/install_mac.sh` — installs AU + VST3 into `~/Library/Audio/Plug-Ins/`, refreshes the
  AudioComponentRegistrar and runs `auval`.
- `build/*Preview` — an offscreen test that exercises the DSP (and for SNIPSNIP, every mode and
  oversampling factor) and renders the faceplate to `*_UI.png`, with no DAW and no audio device.

Icons are generated, not drawn by hand:

```sh
python3 Tools/make_plugin_icon.py "SNIPSNIP" SNIPSNIP/Resources/snipsnip_icon.png
```

The CMake cache stores absolute paths, so a moved folder needs a fresh configure.
