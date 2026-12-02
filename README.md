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
