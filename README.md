# GreasyCratez Tribalz 0.1.0

![Tribalz](docs/screenshots/tribalz.png)

Two-part groove synth • sixteen step keys • 64 patterns • motion sequences on every knob

A small silver-and-blue groove box, built for the MPC's screen: two complete synth parts, each with its own
64-step sequence. Press PLAY, tap keys on and off, and turn knobs while it runs.

## What is in it

- **Two parts**, each with two oscillators (saw, square, triangle; OSC1 also noise), **Ring, Sync and Deci** modulation between them,
  a 24 dB low-pass filter with resonance and an envelope that goes up or down, distortion, and a tempo delay or chorus/flanger.
- **Sixteen step keys in one row.** Tap a key and the step is on. The playing step lights up red. Select shows bars 1 to 4.
- **Faders over the keys** (STEPS pages): pitch, gate, accent, slide, roll and chance for each step.
- **Motion sequences**: switch on REC, turn a knob, and its movement stays in the pattern. All twelve knobs of a part can move, and each
  has its own row of sixteen faders. Smooth glides, Trig Hold jumps with the notes.
- **Each part has its own length**, 1 to 64 steps, so 12 against 16 just works. Sixteenths, thirty-seconds or triplets. Swing 50 to 75 %.
- **64 patterns** in four banks: 32 ready to play, 32 empty. A new pattern waits for the end of the one that plays.
- **Song**: up to 64 places, each a pattern, how often, and a pitch offset.
- **Record** by playing (pads or keys, while it runs) or step by step (REC while it stands still).
- **An LFO per part**, attack, release, accent and pan.
- It follows the MPC's transport, or starts by hand on the MPC's tempo or its own.

## Start here

1. Press **PLAY** on the panel, or start the MPC.
2. Tap some of the keys 1 to 16.
3. Turn **Cutoff** and **Resonance**.
4. Press **REC**, turn Cutoff again, press REC again: the knob now moves by itself.
5. Turn the big dial for the next pattern.

## Pages

| Key | Page |
|---|---|
| F1, F2 | **PART 1**, **PART 2**: the whole panel |
| F3, F4 | **STEPS 1**, **STEPS 2**: sixteen faders for any step value or motion |
| F5 | **SONG** |
| F6 | **MOD**: LFO, attack, release, accent, pan |

On the panel pages the Q-Links are columns, like the knobs: volume, dial, row, column | oscillators | filter | amp and effect. On the fader
pages they are rows of four, like the faders.

**Shift**, then a key: 1 to 4 length, 5 to 7 step size, 8 swing, 9 move the part, 10 copy, 11 clear motion, 12 clear part, 13 paste, 14 random part,
15 undo, 16 take the pattern back as it was last written. **WRITE** keeps your changes in the pattern; press it twice, or pick another
place with the dial or a Pattern Set key first. The project saves everything either way.

**The dial** turns the lit row of the lit column: PATTERN (pattern, tempo, gate time, pitch, step record), SONG, GLOBAL (metronome, tune,
start, protect, follow) and MIDI (keys, channels, velocity, bend range).

**MIDI Keys**: split at C4, part 1, part 2, both, two channels, or let the keys transpose the sequence or pick patterns.

## Status (honest)

- Built and tested on a PC, and tested on an MPC Key 61 (MPC OS 3.11.0.12).
- PC measurements (`python tools/probe.py`): tuning within 0.1 cent; what is out of tune at 1760 Hz lies 56 dB down or lower; the filter
  falls 23.4 dB per octave; steps within 0.03 ms of the beat at every block size; 6000 rounds of random keys, notes, jumps and loads without
  a bad sample.
- **Processor**: 2 to 4 % of one PC core. There is no MPC figure yet.
- No real instrument was measured and nothing was sampled. The sound is our own model.
- There is no audio input, so no input as an oscillator source.
- It is an **instrument**, so it does not run on the MPC Sample. No MPE. It cannot send MIDI. There is no special window for the MPC
  desktop software.

## Patterns (32)

Blue Drum Circle, Rubber Room, Second Line Sync, Porch Light Trance, Tin Roof Electro, Slow Honey, Glass Hammer, Three Against Two, Night Bus,
Jackhammer Ballet, Kite String, Low Tide Dub, Arcade Ghost, Copper Wire, Sunday Organ Lie, Panel Beater, Velvet Undertow, Cutlery Drawer, Moth
Choir, Concrete Swing, Wet Pavement, Hook and Ladder, Triplet Trouble, Cable Spaghetti, Long Division, Bruise Bass, Clockwork Rain, Smoke Signal,
Kick the Fuse, Paper Lantern, Broken Elevator, Last Train Home.

## Install

1. Copy the folder `GreasyCratez - VST - Tribalz` into `VST2 Plugins` at the top of an MPC drive.
2. The MPC needs **MPC OS 3.10.1 or later**, with **Preferences → Enhancements (Beta) → Enable Enhancements** and **External Plugin
   Support** switched on.

## Build

```bash
python tools/build_all.py
```

Needs the MPC Plugin SDK two folders up (or `MPC_SDK`), Python with Pillow and NumPy, and zig. Blender is only needed to bake the panels again
(`python tools/bake.py`).

## Changes

- **0.1.0** First public release.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, Copyright (c) 2026 GreasyCratez. All code, pictures and patterns are our own. Fonts: David Libre, Linux Libertine (digits) and Titillium Web
(SIL Open Font License, texts in `tools/fonts`). Not connected to or endorsed by any maker of synthesizers.
