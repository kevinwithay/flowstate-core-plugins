#!/bin/zsh
# Build (if needed) and install BANGBANG into the user's plugin folders on macOS.
set -e
cd "$(dirname "$0")/.."

if [ ! -d "build/BANGBANG_artefacts/Release/AU/BANGBANG.component" ]; then
    cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
    cmake --build build --target BANGBANG_AU BANGBANG_VST3 -j 10
fi

mkdir -p ~/Library/Audio/Plug-Ins/Components ~/Library/Audio/Plug-Ins/VST3

# BANGBANG supersedes HitDeck
rm -rf ~/Library/Audio/Plug-Ins/Components/HitDeck.component
rm -rf ~/Library/Audio/Plug-Ins/VST3/HitDeck.vst3

rm -rf ~/Library/Audio/Plug-Ins/Components/BANGBANG.component
rm -rf ~/Library/Audio/Plug-Ins/VST3/BANGBANG.vst3

cp -R "build/BANGBANG_artefacts/Release/AU/BANGBANG.component"   ~/Library/Audio/Plug-Ins/Components/
cp -R "build/BANGBANG_artefacts/Release/VST3/BANGBANG.vst3"     ~/Library/Audio/Plug-Ins/VST3/

echo "Installed:"
ls -d ~/Library/Audio/Plug-Ins/Components/BANGBANG.component
ls -d ~/Library/Audio/Plug-Ins/VST3/BANGBANG.vst3

echo
echo "Refreshing the component registrar..."
killall -9 AudioComponentRegistrar 2>/dev/null || true
sleep 1

echo "Validating the AU with auval..."
auval -v aufx BngB FlSt || true
