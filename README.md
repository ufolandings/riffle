# Riffle

A loop slicer instrument for Ableton Live (VST3 + AU, macOS 11+, Apple Silicon and Intel).
Drop in a loop, slice it, hit **Shuffle** for a new groove, lock the steps you like and
re-roll the rest, then drag the result straight onto a track.

## Install

1. Download `Riffle-macOS.zip` from the latest [Release](../../releases/latest) and unzip it.
2. Copy the plugins:
   - `Riffle.vst3` → `~/Library/Audio/Plug-Ins/VST3/`
   - `Riffle.component` → `~/Library/Audio/Plug-Ins/Components/`
   (In Finder: **Go → Go to Folder…** and paste the path.)
3. Riffle isn't signed by Apple, so macOS blocks it until you clear the download flag.
   Open **Terminal** and run:
   ```
   xattr -cr ~/Library/Audio/Plug-Ins/VST3/Riffle.vst3
   xattr -cr ~/Library/Audio/Plug-Ins/Components/Riffle.component
   ```
4. In Ableton: **Settings → Plug-Ins**, make sure *Use VST3 Plug-in System Folders* and
   *Use Audio Units* are on, then click **Rescan**. Riffle appears under
   Plug-ins → Riffle Audio. Put it on a MIDI track.

`Riffle.app` is a standalone version for trying it outside Ableton (run the same `xattr -cr`
command on it if macOS refuses to open it).

## Quick tour

![Riffle](docs/screenshot.png)

- **Load a loop:** drag a WAV/AIFF/FLAC/MP3 (up to 60 s) onto Riffle, or click **Load loop**.
- **Slicing:** *Transient* (the slider sets sensitivity), *Grid* (note lengths over the loop's
  bars; *Auto bars* guesses from Ableton's tempo) or *Fixed* (4–32 equal slices). Click a slice in
  the waveform to hear it. **Shift-click** to split it there.
- **Shuffle** (or press **S**): a new groove for every unlocked step. **Undo** steps back once.
- **Steps:** click to select, click the selected step again (or press **L**) to lock it, right-click
  to clear it, drag one step onto another to swap them, drag a slice (from the waveform or the
  constellation) onto a step to place it. Arrow keys move the selection.
- **Step panel:** pitch, ratchet (repeats within the step), fades, gain, sends to FX A/B, reverse,
  and **Split slice**.
- **Pitch: keep length / classic:** keep length changes pitch without changing speed; classic
  works like an old sampler (higher = shorter).
- **Constellation:** each dot is a slice: left/right = darker/brighter, up = more bass,
  bigger = louder. Click to hear one; drag it onto a step.
- **Feel:** Chance (how often steps play), Nudge (random timing), Rnd pitch, Tighten (shorter hits).
- **FX A** filter + drive, **FX B** tempo-synced delay + reverb. Each step has its own sends.
- **Play from your keyboard:** MIDI notes from C3 upward trigger slice 1, 2, 3…
- **Drag out:** grab the dotted handle and drop it onto an Ableton track to get the rendered loop
  (1, 2 or 4 passes) with effects and tails.
- **Save / Open:** `.riffle` presets keep the audio inside them, so they're safe to send to friends.
  Your Ableton set also stores everything, loop included.

## Building from source

```
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release
```
