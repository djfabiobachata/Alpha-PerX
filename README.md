# Alpha PerX

**A Latin percussion generator for bachata.** Alpha PerX writes and plays güira, bongo and campana parts in the three bachata sections, **Derecho**, **Majao** and **Mambo**, for patterns up to **32 bars** long. Every sound is synthesized inside the plugin, so there are no sample libraries to install. Drag the pattern into your DAW as a MIDI clip, or let Alpha PerX play it in sync with your song.

![Alpha PerX](docs/screenshot.png)

- **Formats:** VST3 (macOS + Windows), AU (macOS), Standalone app (macOS + Windows)
- **Platforms:** macOS 10.13+ (Universal: Apple Silicon + Intel), Windows 10/11 x64
- **Hosts:** FL Studio, Ableton Live, Logic Pro, Cubase, Studio One, Reaper, Bitwig and any other VST3 / AU host
- **Type:** instrument (generator) with MIDI input and MIDI output

## Download

Get the latest installers from the [Releases page](https://github.com/djfabiobachata/Alpha-PerX/releases/latest).

| | Installer | Manual |
|---|---|---|
| **macOS** | `Alpha-PerX-vX-macOS.pkg`: installs the VST3, the AU and the standalone app. Right-click → *Open* | `.zip`: copy the `.vst3` to `/Library/Audio/Plug-Ins/VST3`, the `.component` to `/Library/Audio/Plug-Ins/Components` and the `.app` to `/Applications` |
| **Windows** | `Alpha-PerX-vX-Windows-Setup.exe`: installs the VST3 and the standalone app (Start menu shortcut) | `.zip`: copy the `Alpha PerX.vst3` folder to `C:\Program Files\Common Files\VST3`. `Alpha PerX.exe` is the standalone app |

The builds are **not code-signed**. On macOS, open the `.pkg` with right-click → *Open*. If macOS still blocks it, go to *System Settings → Privacy & Security* and click *Open Anyway*. If you install from the zip, remove the quarantine flag:

```bash
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/VST3/Alpha PerX.vst3"
sudo xattr -dr com.apple.quarantine "/Library/Audio/Plug-Ins/Components/Alpha PerX.component"
sudo xattr -dr com.apple.quarantine "/Applications/Alpha PerX.app"
```

On Windows, if SmartScreen appears, click *More info → Run anyway*.

## Quick start

1. Load **Alpha PerX** as an **instrument** (in FL Studio: add it to the Channel rack).
2. Choose the **Style** (Derecho, Majao or Mambo), the **Length** (1 to 32 bars) and how often a **Fill** is played.
3. Press **GENERATE** until you like the groove, or click the steps to edit it.
4. Press play in your DAW. With **HOST SYNC** on, Alpha PerX follows the song position and tempo.
5. To get MIDI, drag the **DRAG MIDI** button (all lanes) or a lane's **MIDI** chip (one instrument) into the Playlist, the Piano roll or a track of your DAW.

**PLAY** runs the pattern on the internal clock. Use it in the standalone app, or to audition a pattern while the DAW is stopped. The **BPM** display sets the internal tempo. Inside a DAW, the display shows the host tempo in violet.

> If you play Alpha PerX from MIDI that you dragged into the DAW, turn **HOST SYNC** off. Otherwise the internal pattern and the MIDI clip play at the same time.

### FL Studio

- Add Alpha PerX from *Channel rack → +* (it is an instrument, listed under *Generators* once scanned).
- Drag **DRAG MIDI** into the **Playlist** to create a pattern clip, or into the **Piano roll** of any channel.
- To drive another plugin from Alpha PerX in real time, turn on **MIDI OUT** and set a MIDI output port in Alpha PerX's wrapper settings (gear icon → *MIDI* → *Output port*). Then set the same port as the input of the target channel.

## The three bachata sections

| Style | Where it is used | Güira | Bongo | Campana |
|---|---|---|---|---|
| **Derecho** | verses | every eighth note with even weight, with 16th "chiki" pickups depending on Density | all eighths; open tones on the high drum (macho) on beats 1 and 3, the low drum (hembra) on 4 | — |
| **Majao** | choruses | downbeats only, longer scrapes | downbeats only, all four even, low drum still on 4 | — |
| **Mambo** | solos, bridges | the strict "1, 2-and, 3, 4-and" figure, played hard | driving, with slaps and open low tones | bell on every beat (mouth) with the neck on the off-beats |

In the mambo the bongo player usually switches to the bell, so the **Campana** lane is generated only in Mambo. You can still draw bell hits by hand in any style.

Fills are rolls on the last beat (or the last two beats) of the bar before each new phrase. The next downbeat is accented.

## Controls

### Generator

| Control | What it does |
|---|---|
| **Style** | Derecho / Majao / Mambo. Changing it regenerates every unlocked lane |
| **Length (bars)** | 1, 2, 4, 8, 16 or 32 bars of 4/4. Locked lanes are extended by repeating their content |
| **Fill every** | Off, or a fill every 2, 4 or 8 bars |
| **Variation** | How much the bars differ from the main groove. Phrases are built as A-B-A-C, and longer patterns keep mutating gently |
| **Density** | Below 50 % thins out ghost notes, above 50 % adds 16th ghost notes (güira pickups, bongo tips) |
| **Swing** | Delays the off-beat sixteenths, up to a third of a sixteenth |
| **Humanize** | Small late timing offsets (up to 12 ms) and velocity variation. A hit is never played early, so the first downbeat after you press play is never lost |
| **GENERATE** | New random pattern for every unlocked lane |

Swing and Humanize are applied while playing and are also written into the exported MIDI.

### Sequencer

The grid shows two bars at a time. Click a bar in the **BARS** strip above the grid to choose the page. The playhead follows playback.

- **Click** a step: next stroke (for example, bongo Open → Muted → Slap → Tip → empty).
- **Right-click**: clear the step.
- **Shift + click**: accent on / off.
- **Click and drag** along a lane: paint the same stroke on several steps.

Each lane has **M** (mute), **S** (solo), **LOCK** (keep this lane when you generate or change settings), **NEW** (new variation for this lane only), and a **MIDI** chip to drag that lane alone into the DAW.

Changing a generator setting regenerates the unlocked lanes, which replaces your manual edits on those lanes. Lock a lane to protect its edits.

### Symbols

| Lane | Symbols |
|---|---|
| Güira | long bar = long scrape, short bar = short stroke |
| Macho / Hembra | ● open, ◎ muted, ✦ slap, • tip (thumb / fingertip) |
| Campana | ■ mouth, □ neck |

A white dot in the corner marks an accent.

### Sounds

All sounds are physical models computed in real time:

- **Güira**: noise gated by the ridges of the metal cylinder, with the scrape speed changing over a long stroke, through the cylinder's metallic resonances. Models: *Classic Steel*, *Bright Bachatera*, *Dark Vintage*, *Tight Studio*.
- **Bongo**: membrane modes with the pitch drop after the hit, excited by a filtered noise burst for the hand. Open, muted, slap and tip strokes change the damping and the attack. Models: *Wood Classic*, *Fiberglass*, *Vintage Skin*, *Tight Studio*.
- **Campana**: inharmonic plate modes and a stick click. The neck stroke is higher and choked by the hand. Models: *Mambo Bell*, *Bright Bell*, *Dark Bell*.

Each instrument has **Tune** (±12 semitones), **Decay** (or **Length** for the güira scrape) and **Tone**, plus **Level** and **Pan** per lane. The master section has **Room** (a short room reverb) and **Output**. A soft limiter keeps the output below 0 dBFS.

### MIDI map

The same notes are used for MIDI export, MIDI output and MIDI input. Any MIDI you send to Alpha PerX plays its sounds. Exported MIDI is on channel 10, and the güira, open bongo and bell notes follow the General MIDI drum map, so they also work with most drum kits.

| Note | Sound | Note | Sound |
|---|---|---|---|
| 73 | Güira short | 74 | Güira long |
| 60 | Macho open | 61 | Hembra open |
| 62 | Macho muted | 64 | Hembra muted |
| 63 | Macho slap | 65 | Hembra slap |
| 66 | Macho tip | 67 | Hembra tip |
| 56 | Campana mouth | 57 | Campana neck |

**EXPORT .MID** saves the whole pattern as a standard MIDI file (960 PPQ, with the current tempo).

## Performance

Alpha PerX was built to stay smooth in FL Studio and every other host, with no stuttering in the interface:

- **Audio:** about 0.6 % of one CPU core at 48 kHz for a full pattern (about 3.8 % in a worst-case stress test at 192 kHz with 32-sample blocks). Zero latency. The audio thread never allocates memory or takes locks: the pattern reaches it through a lock-free triple buffer, and hits are triggered sample-accurately inside each block.
- **Interface:** the static artwork and the sequencer grid are rendered once into image caches at the screen's real pixel density. While playing, only the playhead column, the meters and the lane LEDs are repainted. There are no continuous full-window repaints. Measured with the software renderer: full repaint about 6 ms, playhead column under 0.05 ms, UI timer tick under 0.01 ms, editing a step about 2 ms.
- **Resizable:** drag the bottom-right corner to resize from 60 % to 160 %. The size is saved with the project.

Your pattern, including manual edits, is saved with the project and restored exactly. Reopening a session never regenerates it.

## Build from source

Requirements: CMake ≥ 3.22 and a C++17 compiler (Xcode 14+ or Visual Studio 2022). JUCE 8 is downloaded automatically.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release            # macOS universal: add -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"
cmake --build build --config Release
```

The plugins and the standalone app are created in `build/AlphaPerX_artefacts/Release/`.

The test suite (Linux) checks the generator, DSP output and CPU cost, MIDI output and export, state handling and GUI paint timing:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release -DALPHA_BUILD_TESTS=ON
cmake --build build --target AlphaPerXTests AlphaPerXHostTest
xvfb-run -a build/AlphaPerXTests_artefacts/Release/AlphaPerXTests test-output
```

### Releases

GitHub Actions builds every push on macOS, Windows and Linux, and validates the plugins with [pluginval](https://github.com/Tracktion/pluginval) and `auval`. Releases are automatic: bump `VERSION` in `CMakeLists.txt` (for example to `1.0.1`) and push to `main`. Once every platform builds and validates, a `v1.0.1` GitHub Release with the installers is published. Pushing a `v*` tag works too.

## Project layout

```
Source/
  Pattern.*              pattern model, bachata rhythm generator, MIDI map, swing / humanize
  MidiExport.*           MIDI file export and drag & drop files
  PluginProcessor.*      sequencer, voice engine, mixer, state
  Parameters.h           parameter layout
  dsp/Voices.h           güira, bongo and campana synthesis
  gui/                   editor, look & feel, widgets, step sequencer view
packaging/               installers, install notes, release notes
tests/                   offline test harness + VST3 host test
```

## Credits & licenses

- Built with [JUCE](https://juce.com) 8.
- Fonts: Anton, Fira Sans and Anonymous Pro, all under the SIL Open Font License (see `Resources/fonts/`).
