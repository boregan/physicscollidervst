#!/bin/bash
# Builds The Collider for this Mac and installs it into your plug-in folders.
# Needs CMake and Apple's Command Line Tools. The full Xcode app is not required.
set -euo pipefail
cd "$(dirname "$0")"

if ! xcrun --find clang++ >/dev/null 2>&1; then
    echo "Apple's compiler isn't set up. Run these two commands, then try again:"
    echo "    sudo xcode-select --reset"
    echo "    xcode-select --install"
    exit 1
fi
if ! command -v cmake >/dev/null; then
    echo "CMake is missing. Install it with:  brew install cmake"
    exit 1
fi

cmake -B build-mac -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
cmake --build build-mac --parallel "$(sysctl -n hw.ncpu)"

echo
echo "Installed. Rescan plug-ins in your DAW and look for The Collider."
echo "Standalone app: $PWD/build-mac/TheCollider_artefacts/Release/Standalone/The Collider.app"
