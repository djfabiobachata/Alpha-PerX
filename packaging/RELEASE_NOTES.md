## Alpha PerX

Latin percussion generator for bachata: **güira** and **bongo** (macho + hembra) from real recordings, with **Derecho**, **Majao** and **Mambo** patterns up to **32 bars**, and drag & drop MIDI.

### New in 1.6.1

- **Fixed: the sound could disappear after a while.** After some minutes of use the instrument could go silent until it was removed from the track and inserted again. The cause was an invalid value (NaN / Inf) getting stuck inside the sound engine. Now, if anything goes wrong inside, it resets itself within one audio block and keeps playing.
- The macOS files are back (the 1.6.0 release only had the Windows files).

### New in 1.6.0

- **New factory kit** from a new studio recording: güira, macho and hembra, each on its own microphone. Bongo: open and muted strokes in three velocity layers, slaps in two, tips; güira: short strokes in three layers and full long scrapes in two. All with round robins.

### New in 1.5.0

- **WAV stems**: drag **DRAG STEMS** (one WAV per instrument) or a lane's **WAV** chip into your DAW. Stems are 24-bit, loop seamlessly, and add up exactly to the mix (no room, no limiter), so each instrument can be mixed on its own track.
- **MIDI per instrument**: every lane has its own **MIDI** chip, and the files are named after the instrument.
- **EXPORT** saves MIDI (all in one or one per instrument), WAV stems, the WAV mix, or everything to a folder.

### New in 1.4.0

- **Wide view**: a full-width sequencer showing 4 or 8 bars at once, with the Generator controls moved below it and the sound panels hidden. The view is saved with the project.

### New in 1.3.0

- The campana (bell) lane is removed: Alpha PerX now focuses on güira and bongo (macho + hembra), with more room for each in the sequencer and sound panels.

### New in 1.2.1

- Güira patterns corrected: **Derecho** plays straight even eighths ("1 and 2 and 3 and 4 and..."), **Majao** plays short strokes on the downbeats. Fills follow real playing: 16th pickups and two long scrapes before the next phrase.
- Variation at 0 % now gives the pure groove.

### New in 1.2.0

- New factory **güira** from real güira recordings: short strokes in three velocity layers and long scrapes in two, each with several round robins.

### New in 1.1.0

- The synthesized sounds are replaced by real recordings: multi-velocity bongo and campana with round robins, and a güira built from real metal scrape recordings (replaced by real güira recordings in 1.2.0).
- **User Kit**: load your own samples from a folder (for example your own güira). The folder is saved with the project.
- New sound models: Natural / Bright / Dark / Tight (güira), Natural / Warm / Bright / Tight (bongo), Mambo / Big / Bright bell.

### Downloads

| | Installer | Manual |
|---|---|---|
| **macOS** (Universal: Apple Silicon + Intel) | `Alpha-PerX-vX-macOS.pkg`: VST3 + AU + standalone app. Right-click → *Open* | `.zip` |
| **Windows** 10/11 x64 | `Alpha-PerX-vX-Windows-Setup.exe`: VST3 + standalone app | `.zip` |

The builds are not code-signed. On macOS use right-click → *Open* (or *System Settings → Privacy & Security → Open Anyway*); on Windows click *More info → Run anyway* if SmartScreen appears. See the README for details.
