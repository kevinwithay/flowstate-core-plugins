#!/bin/zsh
# Build (if needed) and install SQUISH into the user's plugin folders on macOS.
set -e
cd "$(dirname "$0")/.."

if [ ! -d "build/SQUISH_artefacts/Release/AU/SQUISH.component" ]; then
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target SQUISH_AU SQUISH_VST3 -j 10
fi

mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3

# SQUISH supersedes the earlier build of this compressor
rm -rf ~/Library/Audio/Plug-Ins/Components/Stressor.component
rm -rf ~/Library/Audio/Plug-Ins/VST3/Stressor.vst3

rm -rf ~/Library/Audio/Plug-Ins/Components/SQUISH.component
rm -rf ~/Library/Audio/Plug-Ins/VST3/SQUISH.vst3

cp -R "build/SQUISH_artefacts/Release/AU/SQUISH.component"   ~/Library/Audio/Plug-Ins/Components/
cp -R "build/SQUISH_artefacts/Release/VST3/SQUISH.vst3"     ~/Library/Audio/Plug-Ins/VST3/

echo "Installed:"
ls -d ~/Library/Audio/Plug-Ins/Components/SQUISH.component
ls -d ~/Library/Audio/Plug-Ins/VST3/SQUISH.vst3

echo
echo "Refreshing the component registrar..."
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 1

echo "Validating the AU with auval..."
auval -v aufx Sqsh FlSt || true
