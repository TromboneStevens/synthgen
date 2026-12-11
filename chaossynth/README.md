# ChaosSynth

A small polyphonic VST3 synth built with [JUCE](https://juce.com) whose whole
point is the **RANDOMIZE** button: one click rewrites every parameter to a
fresh patch, and a **CHAOS** slider controls how far it strays — from tame and
musical to completely unhinged. No preset files, no reloads: the sound changes
instantly, live, inside your DAW.

This is the native, in-DAW answer to the earlier Python `synthgen` tool, which
could only write Vital preset files that had to be reloaded by hand.

## What it is

- **Formats:** VST3 + a standalone app (same code).
- **Engine:** 2 oscillators (sine/saw/square/triangle) with **unison**
  (up to 7 detuned, stereo-spread copies each — supersaw) and **FM**
  (osc 1 → osc 2 phase mod for metallic/bell/gritty tones) → state-variable
  filter (LP/BP/HP) with its own envelope → amp envelope → waveshaper drive →
  reverb. One LFO routable to cutoff and pitch. A white-noise source and a
  pitch envelope for percussion. 8-voice polyphony.
- **The chaos knob:** scales the sampling window of every randomized parameter.
  At 0 it stays near safe, musical sweet spots; at 1 it uses each parameter's
  full range — wild intervals, screaming resonance, deep modulation, heavy FX.

## Build & install

See **[BUILDING_WINDOWS.md](BUILDING_WINDOWS.md)** for the complete from-zero
Windows setup (Visual Studio + build + installing into FL Studio).

Short version, once a C++ toolchain with CMake is present:

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release   # first run downloads JUCE
cmake --build build --config Release --target ChaosSynth_VST3
```

The plugin lands in `build/ChaosSynth_artefacts/Release/VST3/ChaosSynth.vst3`.
JUCE is fetched automatically (pinned to 9.0.7) — nothing to install by hand.

## Using it

1. Load ChaosSynth on an instrument channel and play some notes.
2. Pick a **Genre** (top bar) to bias the whole synth's style — see below.
3. Click a **category dice** — **Bass / Lead / Pluck / Drum / Random** — to
   select that sound type and instantly roll a patch of it. The selected
   category stays highlighted.
3. Hit **RANDOMIZE** to re-roll a new patch *in the current category*.
4. Drag **CHAOS** up for wilder results, down for tamer ones.
5. Use the **FX** toggles to hear each effect in/out.
6. Tweak any knob by hand; your edits stick until the next randomize.

### Modulation

Two LFOs (each routable to cutoff/pitch, each with optional **tempo sync** to a
musical division — 1/1…1/16, triplet, dotted — locked to the host BPM) plus a
**4-slot modulation matrix**:
each slot routes a **source** (LFO1, LFO2, Amp Env, Filter Env, Velocity) to a
**destination** (Cutoff, Pitch, Osc2 Level, FM, Pan, Volume) with a bipolar
depth. This is what makes patches evolve and feel alive; the randomizer wires
slots up per category (leads get lots of movement, drums almost none).

### Voice

- **Mono** toggle + **Glide** (portamento) for expressive bass/lead slides.
- **Band-limited** saw/square (PolyBLEP) to keep high notes clean (no aliasing).

### Loudness

- An always-on **safety limiter** on the master catches ear-hurting peaks and
  prevents clipping — transparent on normal-level sound, so it doesn't flatten
  dynamics.
- A **Normalize** toggle (on by default) sets the master gain from a per-roll
  loudness estimate so you don't randomly get a super-loud or near-silent patch.
  It only corrects outliers (never squashes), and it works at the output trim —
  the sound's own dynamics are untouched. Turn it off to let loudness run wild,
  or to level patches yourself with a dedicated compressor in production.

### Effects

Five effects, each with an independent on/off toggle plus amount, chained
**drive → chorus → phaser → delay → reverb**. The randomizer engages them with
per-category odds (leads get lush chorus/delay/reverb; drums stay mostly dry).
Delay also has Time and Feedback knobs.

### Genre

A global **Genre** selector biases *every* roll (kick, bass, lead, kit) toward
a style. The category buttons choose *what* you make; the genre chooses the
*style* it's made in.

| Genre | Character |
|---|---|
| **None** | Neutral — the raw randomizer |
| **House** | Punchy short kicks, warm, tempo-synced movement, moderate space |
| **Hardstyle** | Hard, dark, heavily distorted kicks with a long pitch-down tail, dry |
| **Lo-Fi** | Soft, dark/filtered, detuned and wobbly, dusty and characterful |

### Kit mode (drum kit)

Click **KIT MODE** to turn one ChaosSynth instance into a playable kick/snare/hat
drum kit. Hitting **RANDOMIZE** then rolls a whole *coherent* kit: all three
pieces share one "vibe" (the same reverb/space, drive character, pitch centre,
and tightness) so they mesh as a set instead of sounding like three unrelated
noises.

The kit has six pieces: **Kick, Snare, Closed Hat, Open Hat, Clap, Candy**. The
closed hat chokes the open hat (a closed hit cuts the open one's ring, like a
real hi-hat pedal). **Candy** is an ear-candy slot: each kit roll makes it a
random texture/FX sound — a resonant drip, a dusty crackle, a riser, or a
metallic zap — the little ornaments that give a beat life.

Play it two ways:
- **MPC pads** on the right — click to audition each piece. Each pad has a
  **Lock**: lock a piece you love and future rerolls keep it while rerolling the
  rest (the shared vibe stays put).
- **MIDI / piano roll**, on white keys **C4..A4**: Kick C4, Snare D4,
  Closed Hat E4, Open Hat F4, Clap G4, Candy A4. Only those keys sound in kit mode.

### Noise sources

The noise source has three colors, selectable (Advanced tab) or set by the
randomizer: **White** (bright, hats/snares), **Pink** (softer, dusty), and
**Crackle** (sparse vinyl-ish dust impulses for texture).

Turn KIT MODE off to go back to the single-patch synth and its categories.

### Categories

Each category constrains the same engine to a different musical range:

| Category | Character |
|---|---|
| **Bass** | Low octave, low-pass, tight punchy envelopes, mostly dry |
| **Lead** | Bright/cutting, open filter, detuned width, long tails, movement + reverb |
| **Pluck** | Short percussive-tonal hits: fast attack, short decay, ~zero sustain |
| **Drum** | Very short zero-sustain hits with a strong filter drop for a punchy transient |
| **Random** | Anything goes across the full ranges |

The **CHAOS** slider still applies within a category: low keeps it to the safe
heart of that sound, high pushes toward the edges of what the category allows.

Patch state saves/loads with your DAW project like any plugin.

## Code layout

| File | Role |
|---|---|
| `source/Parameters.h` | every parameter ID in one place (the shared contract) |
| `source/PluginProcessor.*` | parameter layout, voices, effects, audio render |
| `source/SynthVoice.*` | one polyphonic voice: oscillators, filter, envelopes, LFO, drive |
| `source/Randomizer.*` | the chaos engine — bounded, chaos-scaled sampling |
| `source/PluginEditor.*` | GUI: knob grid, RANDOMIZE button, CHAOS slider |
| `CMakeLists.txt` | build config; fetches JUCE automatically |

## Roadmap

- More oscillators / wavetables for richer timbres.
- A real modulation matrix (multiple LFOs + envelopes → many destinations).
- More effects (chorus, phaser, delay) in the randomizer.
- Category constraints (Bass / Lead / Pad) like the Python profiles, so the
  dice can be told what *kind* of sound to roll.

## License

GPLv3, matching JUCE's open-source license. JUCE is © its authors and is
fetched at build time, not vendored here.
