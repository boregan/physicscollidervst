#!/bin/bash
# Builds The Collider for this Mac and installs it into your plug-in folders.
# Needs only Apple's Command Line Tools, not the full Xcode app. CMake is fetched privately if missing.
# To undo everything, delete the build-mac folder and the two installed plug-ins.
set -euo pipefail
cd "$(dirname "$0")"

if ! xcrun --find clang++ >/dev/null 2>&1; then
    echo "Apple's compiler isn't set up. Run these two commands, then try again:"
    echo "    sudo xcode-select --reset"
    echo "    xcode-select --install"
    exit 1
fi
cmake=$(command -v cmake || true)
if [ -z "$cmake" ]; then
    # No CMake on this Mac: use a private copy inside build-mac, so nothing is installed system-wide
    version=3.31.6
    name="cmake-$version-macos-universal"
    cmake="$PWD/build-mac/tools/$name/CMake.app/Contents/bin/cmake"
    if [ ! -x "$cmake" ]; then
        echo "Downloading a private copy of CMake..."
        mkdir -p build-mac/tools
        curl -fL -o "build-mac/tools/$name.tar.gz" "https://github.com/Kitware/CMake/releases/download/v$version/$name.tar.gz"
        echo "330b9514f5112e5ed4fb08b8b05803b776fd9b539a6ae12927d14dcc0ee2ba8d  build-mac/tools/$name.tar.gz" | shasum -a 256 -c -
        tar -xzf "build-mac/tools/$name.tar.gz" -C build-mac/tools
    fi
fi

"$cmake" -B build-mac -G "Unix Makefiles" -DCMAKE_BUILD_TYPE=Release
"$cmake" --build build-mac --parallel "$(sysctl -n hw.ncpu)"

echo
echo "Installed. Rescan plug-ins in your DAW and look for The Collider."
echo "Standalone app: $PWD/build-mac/TheCollider_artefacts/Release/Standalone/The Collider.app"
