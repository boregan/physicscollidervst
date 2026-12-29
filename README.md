# The Collider

A synth where notes are particles. Each key throws particles into a 2D chamber; whatever they hit rings at the note's pitch.
VST3, AU and standalone, built with JUCE 8.

## Install on a Mac

**Prebuilt:** on GitHub, open Actions, pick the latest green Build, and download `TheCollider-macOS`. Unzip it (there is a second zip
inside), then copy:

- `The Collider.vst3` to `~/Library/Audio/Plug-Ins/VST3/`
- `The Collider.component` to `~/Library/Audio/Plug-Ins/Components/`

The build isn't notarised by Apple, so clear the download flag once or macOS will block it:

```bash
xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"The Collider.vst3" ~/Library/Audio/Plug-Ins/Components/"The Collider.component"
```

**From source:** `./build-mac.sh` builds and installs both. It needs only Apple's Command Line Tools, not the full
Xcode app; if CMake is missing, the script uses a private copy inside `build-mac`.

## How it works

| Section | What it does |
|---|---|
| Launch | How each note throws particles: one, a fan, a continuous stream or a random scatter |
| Chamber | Click to play and move the launcher, drag its arrow to aim, click a wall's name to change its material |
| Forces | Gravity (drag the pad), attract/repel/orbit fields, charge between particles, chaos-driven tilt, chamber size |
| Body | The ringing: up to 32 partials per surface, with ratios taken from real bars, glasses, drums and strings |
| Zap | An FM chirp on each hit that falls from above and lands on the played note |
| Smear | A feedback delay network whose delay lengths are bent by a Lorenz, Rossler, double-pendulum or LFO source |

Shrink the chamber far enough and the bounces become fast enough to hear as a tone (see *Particle Buzz*).

All notes share one chamber, so held notes knock each other around. Void walls swallow particles; sticky walls soak up their energy.
Double-click a knob to reset it.

## Development

```bash
cmake -B build -DCOLLIDER_BUILD_TESTS=ON -DCOLLIDER_INSTALL_AFTER_BUILD=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`ColliderTests shots DIR` renders the UI to PNG, `wav DIR` renders every preset, and `levels` prints the volume each preset needs to
match the others. The engine in `src/engine` has no JUCE dependency.

JUCE is licensed separately (AGPLv3 or commercial). The UI font, Barlow Condensed, is under the SIL Open Font License (`assets/OFL.txt`).
