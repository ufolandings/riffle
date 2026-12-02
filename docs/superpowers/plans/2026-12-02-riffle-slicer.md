# Riffle Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A JUCE instrument plugin (VST3 + AU + Standalone, macOS universal) that slices one loop, sequences the slices in sync with Ableton, shuffles/locks/edits steps, and exports the result by drag-and-drop.

**Architecture:** A GUI-free `RiffleCore` static library holds all audio logic (analysis, slicing, pattern model, shuffler, voices, sequencer, FX, state, offline render) and is unit-tested on Linux. A thin JUCE `AudioProcessor`/`AudioProcessorEditor` wraps it. The audio thread only reads immutable snapshots (`std::shared_ptr<const EngineSnapshot>` swapped atomically); all analysis and pitch rendering happens on a background thread. GitHub Actions builds macOS universal binaries and publishes a Release.

**Tech Stack:** C++20, CMake ≥ 3.22, JUCE 8.0.4 (FetchContent), Signalsmith Stretch 1.1.x (FetchContent, MIT), Catch2 v3 (FetchContent), pluginval (CI), GitHub Actions (`macos-14`, `ubuntu-24.04`).

**Spec:** `docs/superpowers/specs/2026-12-02-riffle-slicer-design.md`

## Global Constraints

- Product name `Riffle`; company `Riffle Audio`; manufacturer code `Rifl`; plugin code `Rfl1`; bundle id `com.riffleaudio.riffle`. Never use "Superslicer", "Lunacy" or "Virtual Riot" anywhere.
- Instrument: `IS_SYNTH TRUE`, `NEEDS_MIDI_INPUT TRUE`, stereo out, no audio input.
- macOS 11.0 deployment target, `CMAKE_OSX_ARCHITECTURES="arm64;x86_64"`; ad-hoc sign (`codesign --force --deep -s -`).
- Max loop 60 s; max 64 slices; MIDI play mode starts at note 60 (C3).
- Audio thread: no allocation, no locks, no file I/O. Slice starts/ends get a 2 ms de-click ramp.
- Steps store a time position (samples into the loop), not a slice index.
- Pitch mode default **Keep length**; Classic is resampled. Until a pitched buffer is ready, fall back to Classic.
- Repo: public `ufolandings/riffle`. Every push to `main` builds; tags `v*` publish a GitHub Release with `Riffle-macOS.zip`.
- Visual style per the spec's "Visual style" section (exact hex colours).

## Review Focus

1. **Host transport jumps / loops** (Ableton loop brace, scrubbing): playhead PPQ moving backwards must re-sync to the right step, with no stuck notes. → test in Task 8.
2. **Tempo far from the loop's natural BPM** (e.g. 70 vs 174): slices longer than a step must be cut (choked) by the next hit, never overlapping into mush. → test in Task 8.
3. **Odd files**: mono, 96 kHz, 24-bit, < 100 ms, > 60 s, silent. Mono → dual-mono; resampled to the host rate on load; > 60 s rejected with a message; silence → one slice and no crash. → tests in Tasks 2–3.
4. **Reopening an Ableton set without the original file** — state must include the audio. A state blob from a newer/unknown version must not crash. → test in Task 10.
5. **Sample-rate or block-size change mid-session** (Ableton audio prefs): `prepareToPlay` re-called; caches rebuild; no crash. → test in Task 12.

---

## File structure

```
CMakeLists.txt
.github/workflows/build.yml
README.md                         install + xattr instructions
src/core/  (RiffleCore, no juce_gui_*)
  Types.h                SliceMode, PitchMode, StepEdit, Step, Slice, SliceFeatures
  LoopAnalysis.{h,cpp}   loadAudio, detectBars
  SliceDetector.{h,cpp}  detectSlices, splitSlice
  SliceFeatures.{h,cpp}  analyseSlices
  Pattern.{h,cpp}        steps, locks, edits, remap, swap/place/clear
  Shuffler.{h,cpp}       shuffle with seed + undo
  PitchCache.{h,cpp}     Signalsmith-rendered pitched loops per semitone
  Voice.{h,cpp}          one playing slice (gain env, ratchet, reverse, fades, pitch)
  Sequencer.{h,cpp}      host-synced step scheduling + feel + MIDI play
  FxBuses.{h,cpp}        Bus A filter+drive, Bus B delay+reverb
  Engine.{h,cpp}         owns everything; process(); snapshot swap
  State.{h,cpp}          to/from juce::MemoryBlock (+ .riffle files)
  OfflineRenderer.{h,cpp}
src/plugin/
  PluginProcessor.{h,cpp}  APVTS params, wires Engine
  PluginEditor.{h,cpp}
  ui/RiffleLookAndFeel.{h,cpp} Toolbar WaveformView StepStrip StepEditor ConstellationView FxPanel DragOutHandle (.h/.cpp each)
tests/  test_*.cpp (Catch2), tests/TestSignals.h (synthetic click trains, sines)
```

---

### Task 1: Scaffold, repo, CI

**Files:** Create `CMakeLists.txt`, `src/plugin/PluginProcessor.{h,cpp}`, `src/plugin/PluginEditor.{h,cpp}`, `src/core/Types.h`, `tests/test_smoke.cpp`, `.github/workflows/build.yml`, `README.md`, `.gitignore`.

**Interfaces — Produces:** targets `RiffleCore` (STATIC, links `juce_audio_basics juce_audio_formats juce_dsp juce_core`), `Riffle` (juce_add_plugin, formats `VST3 AU Standalone`), `RiffleTests` (links RiffleCore + Catch2::Catch2WithMain, registered with CTest). `Types.h`:
```cpp
enum class SliceMode { Transient, Grid, Fixed };
enum class GridDiv { Quarter=4, Eighth=8, Sixteenth=16, ThirtySecond=32 };
enum class PitchMode { KeepLength, Classic };
struct Slice { int64_t start, end; };                 // samples in loop
struct StepEdit { int pitch=0; int ratchet=1; float fadeIn=0, fadeOut=0; bool reverse=false;
                  float gain=1, sendA=0, sendB=0; };   // fades: fraction of hit length
struct Step { int64_t pos=-1; bool locked=false; StepEdit edit; }; // pos<0 = rest
```

- [ ] **Step 1:** Install Linux deps: `sudo apt-get install -y libasound2-dev libfreetype-dev libx11-dev libxrandr-dev libxinerama-dev libxcursor-dev libxcomposite-dev libgl1-mesa-dev libcurl4-openssl-dev libwebkit2gtk-4.1-dev xvfb`.
- [ ] **Step 2:** Write `tests/test_smoke.cpp`: `TEST_CASE("core links") { Step s; REQUIRE(s.pos == -1); REQUIRE(s.edit.ratchet == 1); }`.
- [ ] **Step 3:** CMake with FetchContent (JUCE `8.0.4`, Catch2 `v3.7.1`, signalsmith-stretch `1.1.1` + its dep `signalsmith-dsp`), empty processor (silence) and editor (1100×700, resizable 900×560–1600×1000, fill #111216).
- [ ] **Step 4:** Run `cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build build && ctest --test-dir build` → smoke test PASS, `Riffle_VST3` builds.
- [ ] **Step 5:** Workflow `build.yml`: job `linux` (build + ctest); job `macos` on `macos-14`: configure universal + `CMAKE_OSX_DEPLOYMENT_TARGET=11.0`, build, ad-hoc sign `.vst3`, `.component`, `.app`, run pluginval (`--strictness-level 5 --validate-in-process`) on the VST3, zip as `Riffle-macOS.zip` with `README.md`, upload artifact; on tag `v*` create Release via `softprops/action-gh-release@v2`.
- [ ] **Step 6:** README: install to `~/Library/Audio/Plug-Ins/VST3` and `/Components`, then `xattr -cr` on both, then Ableton rescan.
- [ ] **Step 7:** Create public repo `ufolandings/riffle`, push, tag `v0.0.1`; verify both CI jobs green and the Release has the zip.

### Task 2: Loop loading and bar detection

**Files:** `src/core/LoopAnalysis.{h,cpp}`, `tests/test_loop_analysis.cpp`, `tests/TestSignals.h`.

**Interfaces — Produces:**
```cpp
struct LoadedLoop { juce::AudioBuffer<float> audio; double sampleRate; }; // always 2 ch
std::optional<LoadedLoop> loadAudio(const juce::File&, double targetRate, juce::String& error);
std::optional<LoadedLoop> loadAudio(juce::InputStream&, double targetRate, juce::String& error);
int detectBars(int64_t numSamples, double sampleRate, double hostBpm); // returns 1,2,4,8
```

- [ ] **Step 1:** Tests: `detectBars(2s@44.1k, 120)` → 1; `(4s,120)` → 2; `(8s,120)` → 4; a 174 BPM 2-bar loop (2.759 s) at host 174 → 2; `(16s, 120)` → 8; loading a mono 96 kHz file at target 48 kHz yields 2 ch, length halved ±1; a 61 s file returns nullopt with error containing "60 seconds"; WAV/AIFF/FLAC round-trip via `juce::WavAudioFormat` writer into a MemoryBlock.
- [ ] **Step 2:** Run, see failures.
- [ ] **Step 3:** Implement. `detectBars`: for bars ∈ {1,2,4,8} compute implied BPM = bars·4·60/seconds; choose the one in [70,180] closest to `hostBpm`; if none in range choose closest to `hostBpm` overall. Resample with `juce::LagrangeInterpolator` per channel. Use `AudioFormatManager::registerBasicFormats()` (covers MP3 on macOS via CoreAudio).
- [ ] **Step 4:** Tests pass. **Step 5:** Commit `feat(core): loop loading and bar detection`.

### Task 3: Slice detection and split

**Files:** `src/core/SliceDetector.{h,cpp}`, `tests/test_slice_detector.cpp`.

**Interfaces — Produces:**
```cpp
struct SliceSettings { SliceMode mode; float sensitivity; /*0..1*/ GridDiv grid; int fixedCount; int bars; };
std::vector<Slice> detectSlices(const juce::AudioBuffer<float>&, double sr, const SliceSettings&);
std::vector<Slice> splitSlice(const std::vector<Slice>&, int index, int64_t at /*-1 = midpoint*/);
constexpr int kMaxSlices = 64;
```

- [ ] **Step 1:** Tests: click train of 8 clicks → Transient at sensitivity 0.5 gives 8 slices with starts within 5 ms of the clicks; sensitivity 0 gives fewer than at 1; Grid 1/16 over 1 bar → 16 equal slices; Grid 1/32 over 8 bars (256) coarsens to 1/8 → 64 → exactly 64; Fixed 8 → 8; silence → 1 slice; slices contiguous, first start 0, last end = length, every slice ≥ 10 ms; `splitSlice(…, 2, -1)` → size+1 with midpoint boundary; split refused (unchanged) at 64 slices.
- [ ] **Step 2:** Run, fail.
- [ ] **Step 3:** Transient = spectral-flux onset detection (1024 FFT, hop 256, `juce::dsp::FFT`), adaptive threshold = median(window 16)·(1 + 4·(1−sensitivity)) + small floor, min gap 30 ms, snap each onset back to the nearest local energy rise within 10 ms; always include 0; cap to 64 by keeping the strongest onsets. Grid: coarsen division until bars·div ≤ 64.
- [ ] **Step 4:** Pass. **Step 5:** Commit.

### Task 4: Slice features (constellation + shuffle input)

**Files:** `src/core/SliceFeatures.{h,cpp}`, `tests/test_slice_features.cpp`.

**Interfaces — Produces:**
```cpp
struct SliceFeatures { float rms, peak, centroidHz, lowRatio /*energy<150Hz / total*/, lengthSec;
                       float mapX, mapY, mapSize; /*0..1 normalised across the slice set*/ };
std::vector<SliceFeatures> analyseSlices(const juce::AudioBuffer<float>&, double sr, const std::vector<Slice>&);
```

- [ ] **Step 1:** Tests: a 60 Hz sine slice has higher `lowRatio` and lower `centroidHz` than a 5 kHz sine slice; `mapX` = normalised centroid (5 kHz slice → 1.0, 60 Hz → 0.0); `mapY` = normalised lowRatio; `mapSize` = normalised rms; single slice → 0.5/0.5/0.5.
- [ ] **Step 2–4:** fail → implement (FFT over first ≤ 4096 samples of each slice) → pass. **Step 5:** Commit.

### Task 5: Pattern model

**Files:** `src/core/Pattern.{h,cpp}`, `tests/test_pattern.cpp`.

**Interfaces — Produces:**
```cpp
class Pattern {
public:
  void setLength(int steps);            // 8, 16, 32; keeps existing steps, new ones rest
  int length() const; Step& at(int); const Step& at(int) const;
  void swap(int a, int b); void place(int step, int64_t slicePos); void clear(int step);
  void toggleLock(int step);
  void resetAll();                       // all rests, no locks, default edits
  static int sliceIndexFor(int64_t pos, const std::vector<Slice>&); // -1 for rest
  std::vector<Step> steps;               // public for State
};
enum class StepDiv { Eighth=2, Sixteenth=4, ThirtySecond=8 }; // steps per beat
```

- [ ] **Step 1:** Tests: `sliceIndexFor` returns the slice containing pos; after re-slicing into finer slices a step's pos maps to the slice containing it (remap is implicit — assert that lock + edit survive and the index is the containing slice); `swap` exchanges whole steps including lock and edit; `place` sets pos and keeps lock/edit; `setLength(8)` then `(16)` keeps the first 8 steps.
- [ ] **Step 2–4.** **Step 5:** Commit.

### Task 6: Shuffler

**Files:** `src/core/Shuffler.{h,cpp}`, `tests/test_shuffler.cpp`.

**Interfaces — Produces:**
```cpp
class Shuffler {
public:
  void shuffle(Pattern&, const std::vector<Slice>&, const std::vector<SliceFeatures>&, uint32_t seed);
  bool undo(Pattern&);   // one level; false if nothing to undo
};
```

- [ ] **Step 1:** Tests (16 steps, 12 synthetic slices with known features, 200 seeds): locked steps never change (pos, edit); unlocked steps' edits reset to default; step 0 holds slice 0 when unlocked; no slice > 3 times consecutively; rest fraction over all seeds within 10–20 %; mean `lowRatio` of slices on downbeats (step % 4 == 0) > mean on off-beats; two different seeds give different patterns; `undo` restores the exact previous pattern and a second `undo` returns false.
- [ ] **Step 2–4:** Weighted sampling: downbeat weight = 0.2 + rms·lowRatio·3; off-beat weight = 0.2 + (centroid norm)·(1 − length norm)·2. `std::mt19937`. **Step 5:** Commit.

### Task 7: Pitch cache and voice

**Files:** `src/core/PitchCache.{h,cpp}`, `src/core/Voice.{h,cpp}`, `tests/test_voice.cpp`, `tests/test_pitch_cache.cpp`.

**Interfaces — Produces:**
```cpp
class PitchCache {             // thread-safe: request from any thread, worker renders
public:
  void setSource(std::shared_ptr<const juce::AudioBuffer<float>>, double sr);
  void request(int semitones);                            // −36..+36 (step ±24 plus random ±12)
  const juce::AudioBuffer<float>* get(int semitones) const; // nullptr until ready; lock-free read
  void waitIdle();                                        // tests/offline render only
};
struct HitParams { Slice slice; StepEdit edit; int extraPitch; PitchMode mode;
                   int64_t gateSamples; float velocity; };
class Voice {
public:
  void start(const HitParams&, const juce::AudioBuffer<float>& loop, const PitchCache&, double sr);
  void render(juce::AudioBuffer<float>& dry, juce::AudioBuffer<float>& sendA,
              juce::AudioBuffer<float>& sendB, int start, int num);
  void stop();          // 2 ms release
  bool active() const;
};
```

- [ ] **Step 1:** Tests: KeepLength +12 on a 0.25 s 440 Hz slice → output length 0.25 s (±2 ms) and dominant frequency 880 Hz ±2 %; Classic +12 → length 0.125 s and 880 Hz; KeepLength with cache not ready falls back to Classic length; reverse plays samples in reverse order; ratchet 3 over a gate of 3000 samples → 3 onsets at 0/1000/2000; first and last 2 ms ramp (first sample |x| < 0.05 on a DC-1 slice); sendA 0.5 writes 0.5× into sendA buffer; `stop()` reaches silence within 2 ms.
- [ ] **Step 2–4:** PitchCache uses `signalsmith::stretch::SignalsmithStretch<float>` `presetDefault`, `setTransposeSemitones`, whole-loop offline render (pad input with `inputLatency()` and trim `outputLatency()`), on a `juce::Thread`; ready buffers published via `std::atomic<const AudioBuffer*>` array of 73, storage owned by the cache (never freed while source unchanged; on `setSource` the old set is retired after a 1 s grace via a release pool). **Step 5:** Commit.

### Task 8: Sequencer

**Files:** `src/core/Sequencer.{h,cpp}`, `tests/test_sequencer.cpp`.

**Interfaces — Produces:**
```cpp
struct Feel { float chance=1, nudge=0; int randomPitch=0; float tighten=0; };
struct HostPosition { bool playing; double ppq; double bpm; };
class Sequencer {
public:
  void prepare(double sr, int maxBlock);
  void process(const HostPosition&, const juce::MidiBuffer&, const EngineSnapshot&,
               juce::AudioBuffer<float>& out, juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB);
  void setSeed(uint32_t);  // feel randomness, deterministic for tests
};
```
`EngineSnapshot` (in `Engine.h`, Task 12; define here first): `{ shared_ptr<const AudioBuffer<float>> loop; double sr; vector<Slice> slices; Pattern pattern; StepDiv div; Feel feel; PitchMode pitchMode; bool seqOn; PitchCache* pitch; }`.

Voices: 1 sequencer voice slot that chokes (new hit → previous `stop()`), plus a pool of 16 for MIDI notes and ratchet/release tails.

- [ ] **Step 1:** Tests (48 kHz, 120 BPM, 1/16 → 6000 samples/step, a click-per-slice loop): with transport playing from ppq 0, 16 hits at multiples of 6000 ±1 across block sizes 64, 512 and 441; transport stopped → silence; ppq jumps from 3.0 back to 0.0 mid-block → next hit is step 0 at the jump point, no hit lost or duplicated (Review Focus 1); at 70 BPM with slices longer than a step, at most one sequencer voice sounds at a time (Review Focus 2); chance 0 → silence, chance 1 → all; nudge 1 → hit offsets within ±3000 samples and not all zero; tighten 1 → gate = 1500 samples; randomPitch 12 → extraPitch values span negative and positive within ±12; rests produce no hit; MIDI note 60 triggers slice 0, note 62 slice 2, note beyond slice count ignored; MIDI velocity 64 → gain ≈ 0.5; seqOn false → only MIDI hits.
- [ ] **Step 2–4:** Step index = floor(ppq · stepsPerBeat) mod length; schedule every step boundary inside the block (sample offset = (boundary − ppqStart) · 60/bpm · sr). Feel decisions are drawn once per (pass, step) so nudge can move a hit earlier into the previous block's tail-free region (clamp offset ≥ 0 within block; early nudges are drawn one step ahead). **Step 5:** Commit.

### Task 9: FX buses

**Files:** `src/core/FxBuses.{h,cpp}`, `tests/test_fx.cpp`.

**Interfaces — Produces:**
```cpp
struct FxParams { int filterType; /*0 LP 1 BP 2 HP*/ float cutoffHz, resonance, drive, returnA;
                  float delayDiv /*beats: .25,.5,.75,1,2*/, feedback, delayMix, reverbSize, reverbMix, returnB; };
class FxBuses { public: void prepare(double sr, int maxBlock);
  void process(juce::AudioBuffer<float>& sendA, juce::AudioBuffer<float>& sendB, juce::AudioBuffer<float>& out,
               const FxParams&, double bpm); void reset(); };
```

- [ ] **Step 1:** Tests: LP at 500 Hz attenuates 5 kHz sine by > 20 dB; drive 1 on a 0.5 sine increases crest-factor-normalised harmonics (3rd harmonic > −40 dB); delay 1 beat at 120 BPM → echo of an impulse at 24000 samples; returnA 0 and returnB 0 → out unchanged; NaN-free after 10 s of white noise at max feedback 0.95.
- [ ] **Step 2–4:** `juce::dsp::StateVariableTPTFilter`, `tanh` drive with makeup gain, stereo delay line (max 2 beats at 40 BPM), `juce::Reverb`; parameters smoothed with `SmoothedValue` 20 ms. **Step 5:** Commit.

### Task 10: State (session recall + .riffle presets)

**Files:** `src/core/State.{h,cpp}`, `tests/test_state.cpp`.

**Interfaces — Produces:**
```cpp
struct RiffleState { /* loop audio + sr, SliceSettings, slices, Pattern, StepDiv, PitchMode, seqOn,
                        juce::ValueTree params (APVTS state), loopName */ };
juce::MemoryBlock writeState(const RiffleState&);            // version 1, zip: state.xml + loop.flac
std::optional<RiffleState> readState(const void*, size_t, juce::String& error);
bool saveRiffleFile(const RiffleState&, const juce::File&); std::optional<RiffleState> loadRiffleFile(const juce::File&, juce::String&);
```

- [ ] **Step 1:** Tests: round-trip preserves audio (max abs diff < 1e-4, FLAC 24-bit), slices, every step field, params; truncated blob → nullopt with error, no crash; `version` = 99 → nullopt "made with a newer Riffle" (Review Focus 4); empty state (no loop) round-trips.
- [ ] **Step 2–4:** `juce::ZipFile::Builder`, `juce::FlacAudioFormat`. **Step 5:** Commit.

### Task 11: Offline renderer

**Files:** `src/core/OfflineRenderer.{h,cpp}`, `tests/test_offline.cpp`.

**Interfaces — Produces:**
```cpp
juce::File renderToWav(const EngineSnapshot&, const FxParams&, double bpm, int passes /*1,2,4*/,
                       uint32_t seed, const juce::File& dir);  // 24-bit WAV, name "Riffle <loopName> <bpm>bpm.wav"
```

- [ ] **Step 1:** Tests: 16 steps 1/16 at 120 BPM, 2 passes → length = 2 bars + tail where tail ≤ 4 s and ends when output < −80 dBFS for 100 ms; with chance 1/nudge 0/randomPitch 0 the render is sample-identical for two different seeds; file is valid 24-bit WAV.
- [ ] **Step 2–4:** Run a private `Sequencer` + `FxBuses` with a synthetic `HostPosition` in 512-sample blocks; `PitchCache::waitIdle()` first. **Step 5:** Commit.

### Task 12: Engine + PluginProcessor

**Files:** `src/core/Engine.{h,cpp}`, `src/plugin/PluginProcessor.{h,cpp}`, `tests/test_engine.cpp`.

**Interfaces — Produces:**
```cpp
class Engine {  // message-thread API; process() is audio-thread
public:
  void prepare(double sr, int maxBlock);
  void loadLoop(const juce::File&, std::function<void(juce::String error)> done); // async
  void setSliceSettings(const SliceSettings&); void splitSlice(int index, int64_t at);
  void shuffle(); bool undoShuffle(); void editPattern(std::function<void(Pattern&)>);
  void setFeel(const Feel&); void setPitchMode(PitchMode); void setStepDiv(StepDiv); void setSeqOn(bool);
  void audition(int sliceIndex);
  std::shared_ptr<const EngineSnapshot> snapshot() const; const std::vector<SliceFeatures>& features() const;
  int currentStep() const;   // atomic, for UI playhead
  void process(const HostPosition&, juce::MidiBuffer&, juce::AudioBuffer<float>& out, const FxParams&);
  RiffleState getState() const; void setState(const RiffleState&);
  juce::ChangeBroadcaster changes;
};
```
APVTS parameter IDs (automatable): `chance` 0–100 % (def 100), `nudge` 0–100 (0), `randPitch` 0–12 (0), `tighten` 0–100 (0), `filterType`, `cutoff` 20–20000 Hz log (2000), `reso` 0–1 (0.2), `drive` 0–1 (0), `returnA` 0–1 (0.8), `delayDiv` choice, `feedback` 0–0.95 (0.35), `delayMix` 0–1 (0.5), `revSize` 0–1 (0.5), `revMix` 0–1 (0.3), `returnB` 0–1 (0.8), `outGain` −24–+6 dB (0).

- [ ] **Step 1:** Tests: `prepare(44100,512)` then `prepare(96000,128)` with a loop loaded keeps playing correct step timing at 96 kHz and rebuilds the loop at the new rate (Review Focus 5); `getState`/`setState` round-trip through `writeState`/`readState`; snapshot swap during process (one thread editing pattern 1000×, another processing) has no data race under `-fsanitize=thread`.
- [ ] **Step 2–4:** Processor reads host position via `getPlayHead()->getPosition()`; `getStateInformation` → `writeState`; `setStateInformation` → `readState` (on error keep defaults, log). Keep the source file at the original rate so `prepare` can re-resample. **Step 5:** Commit.

### Task 13: Editor part 1 — look, toolbar, waveform, step strip  → **Checkpoint 1**

**Files:** `src/plugin/PluginEditor.{h,cpp}`, `src/plugin/ui/RiffleLookAndFeel.*`, `Toolbar.*`, `WaveformView.*`, `StepStrip.*`.

**Interfaces — Consumes:** Engine API above. **Produces:** `sliceColour(int index, int count) -> juce::Colour` (HSL hue 330→160, s 0.65, l 0.68) in `RiffleLookAndFeel.h`; `selectedStep` held by the editor and passed to children via `std::function<void(int)> onSelectStep`.

- [ ] **Step 1:** Unit test `sliceColour(0,12)` hue ≈ 330°, `(11,12)` ≈ 160°.
- [ ] **Step 2:** Toolbar: logo text "riffle" #9FE1CB, Load button (+ file drag-and-drop onto the whole editor; error shown inline in #F09595), slice-mode combo, sensitivity slider (Transient only), grid/fixed-count combo, bars combo (Auto,1,2,4,8), steps (8/16/32) and step size combos, Pitch mode toggle, Seq on/off, Save/Load preset buttons, Shuffle (filled #1D9E75, label #04342C), Undo.
- [ ] **Step 3:** WaveformView: min/max peaks cached per pixel, slice segments coloured, markers #d8d9de, click selects a slice + auditions it, shift-click splits there, drag a slice onto a step.
- [ ] **Step 4:** StepStrip: per spec mockup; click selects; click selected toggles lock; drag step→step swaps; right-click clears; playhead highlight from `currentStep()` at 30 Hz.
- [ ] **Step 5:** Headless screenshot check: Standalone run under `xvfb-run`, `juce::Component::createComponentSnapshot` of the editor saved to PNG by a `--snapshot out.png` CLI flag; view it and compare to the mockup.
- [ ] **Step 6:** Commit, tag `v0.1.0`. **Checkpoint 1:** ask the user to install the Release and confirm in Ableton: loads, syncs to tempo, Shuffle/lock work, MIDI C3+ plays slices, project reopen restores.

### Task 14: Editor part 2 — step editor, constellation, FX, drag-out, presets

**Files:** `src/plugin/ui/StepEditor.*`, `ConstellationView.*`, `FxPanel.*`, `DragOutHandle.*`, `PluginEditor.cpp`.

- [ ] **Step 1:** Knob component per mockup (value arc in the knob's colour, pointer #d8d9de, label #8a8d96). StepEditor: Pitch, Ratchet, Fade in, Fade out, Gain, Send A (#ED93B1), Send B (#85B7EB), Reverse toggle, Split button; all edit the selected step via `Engine::editPattern`.
- [ ] **Step 2:** ConstellationView: dots at (mapX, mapY), radius 4 + mapSize·10 px, slice colour, selected ring white; click auditions; drag onto StepStrip places it (`juce::DragAndDropContainer` on the editor, description `"slice:<index>"`).
- [ ] **Step 3:** FxPanel: Feel row (Chance, Nudge, Rnd pitch, Tighten) + FX A (type, cutoff, reso, drive, return) + FX B (time, feedback, delay mix, size, verb mix, return) bound with `SliderAttachment`s.
- [ ] **Step 4:** DragOutHandle: on mouse-drag start, render via `OfflineRenderer` (passes combo 1/2/4) into `~/Library/Caches/Riffle/` then `performExternalDragDropOfFiles({path}, false)`; show "Rendering…" while waiting (render on a background thread; begin the OS drag when done and the mouse is still down, else show "Drag again").
- [ ] **Step 5:** Preset Save/Load with `juce::FileChooser` defaulting to `~/Music/Riffle/Presets`, extension `.riffle`.
- [ ] **Step 6:** Snapshot screenshot as in Task 13; compare to mockup. Commit.

### Task 15: Final verification and release

- [ ] **Step 1:** `ctest` all green on Linux; CI macOS green with pluginval strictness 5 passing for VST3; `auval -v aumu Rfl1 Rifl` passes in CI.
- [ ] **Step 2:** README final: install, xattr, Ableton rescan (Preferences → Plug-ins → Rescan), quick tour of controls.
- [ ] **Step 3:** Tag `v1.0.0`; confirm Release zip contains `Riffle.vst3`, `Riffle.component`, `Riffle.app`, `README.md`. **Checkpoint 2:** user tests export, constellation, presets in Ableton.
