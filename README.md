# The Collider

A physics drum machine. Balls ricochet around a world you build, every collision lands on the beat, and the drums are patched together
like a modular.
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

**Distance is time.** Balls fly around a box and set off whatever drum they hit. Each flight is stretched to last a whole number of grid
steps, so every collision lands in time with your song. Move a drum further away and the gap before it gets longer. The path ahead is
drawn with a dot for each sixteenth, and the grid underneath shows the pattern that comes out.

- **Play:** press play in your DAW (or the plugin's play button) and pick a world. **New world** searches for a fresh one that grooves
  in the chosen style; **Vary** makes a sibling of the current one.
- **Shape:** drag drums, pull their ends to turn and stretch them, drag a ball's arrow to aim it. Drag new sounds in from the right.
  Shift snaps angles. Right-click or Delete removes. Cmd-Z undoes.
- **Your samples:** click **Use my samples** and pick a folder of one-shots or loops (add as many folders as you like). Loops are cut
  into single hits. New worlds then draw their snares, hats and percussion from it. Select a drum to step through samples with the
  arrows, or drop a file straight onto it. **Blend** goes from the sample to the synth. Files are read where they are, never copied, so
  keep them in place.
- **New sounds:** keeps the beat and swaps the drums.
- **Kinds:** most drums come in several characters. Select a drum and click **Kind**.
- **Patch:** select a drum and pull its small ring onto another. A cable either triggers the second drum a few steps later or bends its
  pitch with the first drum's audio.
- **Overrule:** click an empty step to pin a hit there, or a hit to mute it. Pins (marked with a hole) survive Chaos.
- **Glue and Room:** Glue squeezes the drums into one kit; Room puts a small space around them.
- **Perform:** every big dial can be automated. Smash shatters hits into rolls.
- **Swing:** drags the in-between hats and percussion behind the beat while the kick, snare and sub stay locked.
- **Export:** drag **Drag MIDI** onto a track. MIDI notes C1 (36) and up play the drums; 48 and above transpose the tuned ones, with
  60 as the original pitch.

## Development

```bash
cmake -B build -DCOLLIDER_BUILD_TESTS=ON -DCOLLIDER_INSTALL_AFTER_BUILD=OFF
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

`src/engine` has no JUCE dependency. `solve()` in `Scene.cpp` turns a world into a pattern and is a pure function, so the audio thread
and the UI compute the same thing. `ColliderTests shots DIR` renders the UI, `wav DIR` renders every world, `sounds` profiles each drum.

JUCE is licensed separately (AGPLv3 or commercial). The UI font, Barlow Condensed, is under the SIL Open Font License (`assets/OFL.txt`).
