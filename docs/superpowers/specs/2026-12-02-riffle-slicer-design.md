# Riffle — a SuperSlicer-style slicer instrument (design)

Date: 2026-12-02
Status: approved by the user 2026-12-02

## Intent and the why

The user produces in **Ableton Live on macOS** and wants a sample-slicer plugin that works like
Virtual Riot × Lunacy's *Superslicer*: drop in a loop, chop it up, hit a button to get a fresh
groove, keep the bits you like and re-roll the rest, tweak individual slices, play slices from a
MIDI keyboard, and drag the result straight into the arrangement. It must run inside Ableton as a
real plugin (VST3; AU as well since it's free to add).

Success = the user loads it on an Ableton instrument track, drops a drum/vocal/melodic loop in,
gets usable grooves within seconds, and drags a rendered loop out onto a track.

## Goals (version 1)

1. **Load** one WAV/AIFF/FLAC/MP3 loop by drag-and-drop or a Load button (max 60 s).
2. **Slice modes:** Transient (sensitivity knob), Grid (1/4, 1/8, 1/16, 1/32 of the detected loop length), Fixed count (4/8/16/32 equal slices).
3. **Loop length detection:** guess the loop's bar count from its duration and the host tempo
   (assume 4/4; choose 1, 2, 4 or 8 bars whose implied BPM falls in 70–180). The user can override
   bar count. Playback is slice-based, so the loop follows Ableton's tempo by triggering slices on
   the grid — no time-stretching.
4. **Sequencer:** 8, 16 or 32 steps; step size 1/8, 1/16 (default) or 1/32. Syncs to Ableton's
   playhead and plays while the transport runs (a "Seq on/off" toggle). Each step holds a slice or
   is empty (rest).
5. **Shuffle (one-click sequencing):** fills all unlocked steps with a new pattern. It must sound
   musical, not uniformly random — see "Shuffle behaviour".
6. **Lock & re-roll:** a lock on each step; Shuffle never touches locked steps.
7. **Manual reorder:** drag a step onto another to swap them; drag a slice from the waveform or the
   constellation onto a step to place it; right-click a step to clear it.
8. **Feel controls** (global, applied live on every pass of the pattern, re-randomised per pass):
   - **Chance** 0–100 %: probability that each filled step plays (100 % = always).
   - **Nudge** 0–100 %: random timing offset, up to ±1/2 of a step at 100 %.
   - **Random Pitch** 0–12 semitones: random per-hit pitch offset within ± range.
   - **Tighten** 0–100 %: shortens each hit (gate) so hits stop sooner and overlap less;
     0 % = slice plays its full length (cut by the next hit, monophonic choke), 100 % = 25 % of
     a step.
9. **Per-step edits** (the selected step): Pitch (−24…+24 st, whole semitones; how it sounds is set by the global
   Pitch mode below), Ratchet (1, 2, 3, 4 repeats within the step), Fade in, Fade
   out, Reverse, Gain, Send A, Send B. Edits belong to the step, so the same slice can appear twice
   with different settings. Shuffle resets edits on the steps it rewrites (locked steps keep theirs).
9b. **Pitch mode** (global toggle, requested by the user): **Keep length** (default) — pitch
    changes without changing the slice's length or speed; **Classic** — resampled, so pitching up
    shortens the slice like an old sampler. Applies to per-step Pitch, Random Pitch and MIDI play
    mode alike. Keep length uses the Signalsmith Stretch library (MIT licence): pitched versions of
    the loop are rendered on a background thread per semitone actually needed (step pitches plus
    the Random Pitch range) and cached, so the audio thread only plays back buffers and no latency
    is added. Until a pitched version is ready, that hit falls back to Classic.
10. **Split:** split the selected slice in two at its midpoint (or at a point clicked in the
    waveform). Slice list updates; steps that used it keep using the first half.
11. **FX buses:** Bus A = state-variable filter (LP/BP/HP, cutoff, resonance) → drive (amount);
    Bus B = tempo-synced stereo delay (time 1/16–1/2, feedback, mix) → reverb (size, mix).
    Each bus has a return level. Dry signal + both returns → output gain.
12. **Play mode (MIDI):** notes from **C3 (MIDI 60)** upward trigger slice 1, 2, 3… one-shot
    with velocity → gain. Works alongside the sequencer (both can sound at once).
13. **Slice constellation:** a 2D map of slices as dots: x = brightness (spectral centroid),
    y = low-end weight, dot size = loudness, colour = position in the loop. Click to audition;
    drag onto a step to place.
14. **Drag-to-DAW export:** a drag handle renders the current pattern offline (choice of 1, 2 or
    4 passes, at host tempo, including FX and a tail of up to 4 s) to a 24-bit WAV in a temp
    folder, then starts an OS file drag so the user drops it onto an Ableton track. Randomised
    feel is baked in as rendered.
15. **Presets:** plain Save / Load buttons using a file dialog (default folder
    `~/Music/Riffle/Presets`). A `.riffle` file holds the full state with the loop audio inside
    (same data as session recall), so it never has missing files. No preset browser and no
    factory presets in v1.
16. **Session recall:** the full state *including the loop audio* is saved in the Ableton
    project (plugin state), so reopening a set restores everything.

## Non-goals (deferred)

- Multiple loops at once, key detection/matching, beat matching between loops.
- RMS / loudness slicing mode.
- Preset browser, factory presets, community preset sharing, accounts, online anything.
- A bundled sample library.
- Time-stretching the loop to tempo (stretching is used only for Keep-length pitch); Windows/Linux release builds; AAX.

## Anti-goals (failure even if it "works")

- Clicks, dropouts or crashes in Ableton. No allocation or locks on the audio thread; slice
  starts/ends get a short (~2 ms) de-click fade.
- Losing the user's work when they reopen a project.
- Using Superslicer's / Lunacy's / Virtual Riot's name, artwork, presets or samples.
- A plugin macOS refuses to open with no explanation (install doc must cover it).

## Constraints

- Platform: macOS 11+, universal binary (Apple Silicon + Intel). Host: Ableton Live 11/12.
- Plugin type: **instrument** with MIDI in, stereo out (goes on an Ableton MIDI track).
- Built by **GitHub Actions on a macOS runner**; the user downloads a zip of `Riffle.vst3`,
  `Riffle.component`, and a standalone `Riffle.app`. Binaries are ad-hoc signed
  (`codesign -s -`), not notarised; the README tells the user to run
  `xattr -cr ~/Library/Audio/Plug-Ins/VST3/Riffle.vst3` (and the AU path) once.
- The builder works on Linux: the DSP/engine must build and be unit-tested on Linux too, and
  the CI also builds on Linux. UI is checked via screenshots of the standalone/headless render.
- Licensing: JUCE under its free/personal (GPLv3-or-personal) terms is acceptable for personal use.

## Approaches considered

1. **JUCE C++ plugin, built by GitHub Actions (chosen by the user).** Industry-standard framework,
   one codebase gives VST3 + AU + standalone; CI on Apple's runners gives a universal binary with
   nothing installed on the user's Mac. Trade-off: needs a GitHub repo; unsigned plugin needs one
   Terminal command.
2. JUCE plugin built locally in Xcode. Same code, no GitHub, but a 10 GB Xcode install and build
   steps on the user's side. Not chosen.
3. Max for Live device. Ableton-native, but needs Live Suite and a slicer this complex is awkward
   in Max; the user asked for a VST. Dropped.

## Decided by the user

- VST plugin inside Ableton on Mac; build via GitHub Actions.
- Core feature set I proposed, plus only these Superslicer extras: slice constellation, split,
  and manual reorder. Multi-loop, RMS mode, shareable presets and preset browser were offered and
  declined.

## Builder's calls (stated, user can override)

- Name **"Riffle"** (a riffle is a card shuffle) — avoids any Superslicer branding.
- JUCE 8 via CMake FetchContent; C++20; JUCE's own DSP (`juce::dsp::StateVariableTPTFilter`,
  `juce::Reverb`, a hand-written delay line).
- Per-step (not per-slice) edits; monophonic choke for the sequencer voice, up to 16 voices for
  MIDI play mode and ratchets/tails.
- UI: dark custom LookAndFeel, resizable, default ~1100×700. Layout top→bottom: toolbar (load,
  slice mode, sensitivity, bars, Shuffle, Seq on/off, preset Save/Load) → waveform with slice
  markers → sequence strip → constellation (right) + per-step panel (left) → feel knobs + FX
  buses + drag-out handle.

## Visual style (approved by the user from a mockup)

- Sleek, flat, dark: window #111216, panels #1a1c22 with 0.5 px #2a2d35 borders, 8 px radius,
  text #d8d9de / labels #8a8d96. No glows or gradients.
- Brand accent teal (#9FE1CB text, #1D9E75 Shuffle button with #04342C label) — the only
  filled button. Lock icons amber #FAC775. FX A pink #ED93B1, FX B blue #85B7EB.
- Each slice has one colour from a pink→teal hue sweep by its position in the loop
  (hsl 330→160, 65 %, 68 %), used consistently in the waveform, step cells and constellation.
  The selected step's slice is highlighted in all three views.
- Rotary knobs with a coloured value arc and a pointer; small caps-free labels under them.
- Layout (top→bottom): toolbar (logo, file, slice mode, sensitivity, bars, Pitch mode, save,
  Shuffle) → waveform with slice markers → 16/32-step strip (step colour bar + number or lock)
  → step editor (left) + constellation (right) → Feel | FX A | FX B | drag-out handle.

## Shuffle behaviour (guidance)

- Analyse each slice once: RMS, peak, spectral centroid, low-band energy, length.
- Strong, low-heavy slices are weighted toward downbeats (steps 1, 5, 9, 13 at 1/16);
  bright/short slices toward off-beats; ~10–20 % rests; avoid the same slice more than 3 times in
  a row; keep the original slice 1 on step 1 by default.
- Each press gives a different result (new random seed). Undo of the last shuffle (one level).

## Settled after builder review (builder's calls)

- **Grid mode = note values** (1/4, 1/8, 1/16, 1/32 notes) over the detected bar count in 4/4.
  Fixed count = N equal pieces. **Hard cap: 64 slices** in every mode; if a grid would exceed it,
  the grid is coarsened to the next note value that fits. 64 slices from C3 ends at MIDI 123.
- **Steps store a time position (the slice's start time in the loop), not an index.** When the
  slicing changes (mode, sensitivity, bars, split), each step is remapped to the new slice that
  contains its stored time; locks and per-step edits are kept. Loading a new loop resets the
  pattern (fresh Shuffle, all locks cleared).
- **Export uses a fresh roll** of the feel randomness (the renderer runs the same engine offline
  with a new seed). With Chance at 100 % and Nudge/Random Pitch at 0 the export is exactly the
  pattern on screen.
- **Delivery:** each CI build attaches the zip to a GitHub Release, which can be downloaded
  without logging in. The user tests in Ableton at two checkpoints: after sequencer + host sync
  works, and at the end (export, constellation, presets).

## Left to the builder

Exact detector algorithms and default thresholds, parameter smoothing, exact automation
parameter list exposed to Ableton (at minimum: the four feel knobs, FX parameters, output gain),
code layout, test framework, preset file versioning, UI styling details within the layout above.
