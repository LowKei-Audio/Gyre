# Gyre User Guide

**Phaser by LowKei Audio.** Swing it, or let it rise forever.

**A phaser with a current. Swing it, or let it rise forever.**

Gyre is a phaser from LowKei Audio. It does everything a classic phaser does (the warm studio sweep, the bouncy four-stage pedal, the throbbing vibe) and then goes further. **Rise** and **Fall** turn it into the **Vortex**, a sweep that climbs or falls endlessly and never arrives. **Keel** keeps your bass completely dry, so Gyre is safe on full mixes and 808s. Two performance buttons, **WHIRL** and **ANCHOR**, spin the current up or stop it dead for drops and transitions.

| | |
|---|---|
| Version | 1.0.1 |
| Formats | VST3, CLAP and standalone app |
| System | Windows, 64-bit |
| Factory presets | 44 |

## Install

1. Close your DAW and run **Gyre-1.0.1-Windows-Setup.exe**.
2. Choose the plugins with the standalone app, or the plugins only.
3. Open your DAW and rescan your plugins. Gyre is listed under **LowKei Audio**.

Windows may show a SmartScreen notice the first time. Choose **More info > Run anyway**.

| Item | Location |
|---|---|
| VST3 | `Gyre.vst3` in `C:\Program Files\Common Files\VST3` |
| CLAP | `Gyre.clap` in `C:\Program Files\Common Files\CLAP` |
| Standalone app (optional) | `C:\Program Files\LowKei\Gyre` |

To update, run the newer installer over the old version. To remove Gyre, open **Windows Settings > Apps > Installed apps**.

### Add Gyre to your DAW

| DAW | Steps |
|---|---|
| **FL Studio** | Options > **Manage plugins** > **Find installed plugins**. Then add Gyre to a mixer insert slot. VST3 and CLAP both work; use one format per project. |
| **Serato Studio** | Setup (cog icon) > **Plugins**. Turn on **Default VST Folder** and click **Scan**. Show the FX panel for a deck or track, then drag Gyre onto an FX slot. Serato Studio uses the VST3. |
| **Ableton Live** | Options > Preferences > **Plug-Ins**. Turn on **Use VST3 Plug-In System Folders** and click **Rescan**. |
| **Reaper, Bitwig Studio** | Rescan in the plugin settings. VST3 and CLAP both work. |


## Quick start

![Easy view](images/guide-easy.jpg)

1. Put Gyre on keys, guitar, a synth or a full mix. It opens in the **Easy** view.
2. Pick a **Character** tile: Clean, Classic, Vibe or Deep.
3. Choose the **Motion**: **Swing** for a classic sweep, **Rise** or **Fall** for one that never ends.
4. Set **Speed**, **Depth**, **Freq** and **Feedback**. Turn on **Sync** to follow your tempo.
5. Watch the ring in the middle: each dent is a notch you can hear.

For a build-up, try *Spiral Staircase*. For a full mix, try *Bus Motion*.

## The two views

![Pro view](images/guide-pro.jpg)


Switch views with **EASY / PRO** at the top of the window. Switching never changes the sound.

## How it works

```
Input -> Drive -> Phaser core (2-24 stages) -> Blend with the input -> Tone -> Keel -> Output
                     ^          |
                     +-Feedback-+
```

A phaser passes your sound through a chain of **allpass stages**. Each stage shifts the phase of some frequencies without changing their level. When that shifted copy is mixed back with the original, the frequencies that end up out of phase cancel, and you hear **notches**. Sweep the stages and the notches move: that is the phaser sound. More stages make more notches. **Feedback** sends the output back into the stages, which sharpens the notches and adds resonant peaks between them.

The **Current** is what moves the notches:

- **Swing** sweeps them up and down around **Freq**, with any of eight shapes, including your own 16-step pattern.
- **Rise** and **Fall** are the **Vortex**. Three phasers run a third of a turn apart. Each one sweeps up (or down) through the range while it fades in and back out, so there is always one arriving as another leaves. The result is a sweep that rises or falls forever, the audio cousin of a barber's pole.

## Easy view

| Control | What it does |
|---|---|
| **The gyre** | The display in the middle. The ring is the live frequency response of the phased sound, drawn around a circle: 20 Hz at the top, rising clockwise through 100 Hz, 1 kHz and 10 kHz. The dents are the notches; the bulges are feedback peaks. It is computed from exactly what the audio is doing. The spiral arms turn with the current. |
| **Character** | Four one-click tiles. **Clean**: ideal, perfectly matched stages. **Classic**: analogue part mismatch and a warm feedback loop. **Vibe**: the uneven stages and lagging photocell of the classic vibe pedal (the sweep rises fast and sinks lazily). **Deep**: two families of notches an octave or more apart. |
| **Motion** | **Swing**, **Rise** or **Fall** (see above). |
| **Stages** | 2 to 24. Two stages give one gentle notch; four is the classic pedal; 24 gives twelve deep notches. |
| **Blend** | **Phase**: classic notches. **Inverse**: the notches become peaks (thin and nasal). **Vibrato**: phase only, no dry signal, so you hear pitch wobble instead of notches. |
| **Speed / Depth / Freq / Feedback** | How fast the current turns, how many octaves it sweeps, where it is centred, and how resonant it is (+ is vocal and whooshing, - is hollow and metallic). |
| **Sync, Shape** | Lock the current to your tempo (Speed becomes a note value), and pick the sweep's shape (Swing only). |
| **Phase** | How far apart the left and right sides sweep (0° = a mono sweep, 180° = opposite). |
| **Keel** | Everything below this frequency stays exactly dry, so the bass never phases. 20 Hz = off. |
| **ANCHOR** | Stops the sweep exactly where it is, giving you a fixed, tuned phaser, until you release it. When synced, the sweep glides back onto the beat afterwards. |
| **WHIRL** | Spins the current up (up to 16 times faster, never past 20 Hz), like a rotating speaker going fast, and pushes the feedback a little. Let go and it coasts back down. When synced, it glides back onto the beat afterwards. |
| **HOLD / LATCH** | Under each button. **Hold**: engaged only while pressed. **Latch**: click on, click off. Right-click a button for the same choice. |
| **Macros** | **Swirl** (more resonance and depth), **Motion** (a free current turns faster; a synced one sweeps deeper and wider), **Color** (drive, stage spread and a brighter tone), **Width** (the sides sweep further apart and the image widens). Every preset assigns all four. |
| **Mix / Output** | Dry/phased blend and final level. |

The bar at the top has the preset browser (click the name for a categorised menu, or use the arrows), **SAVE**, **A/B** compare (right-click to copy), and the dice: **Spin**, a random but always musical current.

## Pro view

### CORE page

| Control | What it does |
|---|---|
| **Character, Stages, Blend** | As in the Easy view. |
| **Freq** | Centre of the sweep, 40 Hz to 12 kHz. |
| **Depth** | How far the notches sweep, in octaves (0 = they stand still). In the Vortex, the range each phaser travels. |
| **Spread** | How far apart the stages sit. 0 puts every stage on the same frequency for the deepest, sharpest notches; more gives softer, wider ones. |
| **Feedback** | -95% to +95%. A saturator inside the loop keeps even the maximum safe. |
| **Drive** | Warm saturation into the stages, gently auto-levelled. |
| **Tone** | Tilts only what the phaser changes: dark keeps the swirl in the low mids, bright keeps it up top. Where it is filtered away, your sound passes untouched. |
| **Keel** | As in the Easy view. |
| **Mix, Width, Output** | Blend, stereo width of the processed sound, and final level. |

### MOTION page

| Control | What it does |
|---|---|
| **Motion** | Swing, Rise or Fall. |
| **Shape** | Swing only: **Sine**, **Triangle**, **Ramp Up**, **Ramp Down**, **Square**, **S&H** (a new random position each cycle), **Smooth Rnd** (gliding random), **Steps** (your step pattern). Every shape has its sharp corners rounded off, so the notches never jump. |
| **Stereo** | **Linked**: the right side runs ahead of the left by **Phase**. **Counter**: the right side turns the other way (in the Vortex, the left rises while the right falls). |
| **Sync, Rate** | Free speed in Hz, or locked to your tempo as a note value (for Steps, the length of each step). |
| **Envelope** | Your playing moves the notches. **Envelope** sets how far (up to 4 octaves): + louder sweeps up, - louder sweeps down. **Attack**, **Release** and **Gain** shape the follower. |
| **Steps** | Drag across the bars to draw where the notches sit on each step; double-click a bar to reset it. **Steps** sets the pattern length (1 to 16), **Glide** slides between steps. The playing step glows. |

### MOD page

Two LFOs (seven shapes each, free or synced), the **Envelope** follower, **Drift** (random, stepped to gliding) and a 16-slot **modulation matrix**. Sources: LFO 1, LFO 2, Envelope, Drift, **Current** (Gyre's own sweep, so you can make other controls move with the notches) and the four macros. Right-click any knob to modulate it from a source, assign it to a macro, or remove its modulation. Modulated knobs show their range and their live position.

### GLOBAL page

Input and Output levels, Mix, Width, Bass Mono, **Delta** (hear only what Gyre adds), the **Safety Limiter** (on by default; holds -0.3 dBFS), **Whirl** spin-up time and depth, **Free Tempo** for the standalone app, the **Random Seed** (same seed = same component tolerances and random patterns every time), and **Clear on Stop**. With Clear on Stop off (the default), the feedback tails keep ringing when your DAW stops, seeks or loops. With it on, they fade out smoothly when you stop (about 80 ms). Presets, Spin and A/B leave this switch as it is, and your project remembers it.

## Tips for DJs (Serato Studio)

- **Drop trick:** set ANCHOR to **LATCH**, drop the anchor on the last beat before the drop, and lift it on the one.
- **Build-ups:** **Spiral Staircase** rises for four bars, locked to the tempo. For a faster build, hold **WHIRL** on any preset.
- **Full mixes:** **Bus Motion** and **808 Safe Swirl** keep the low end dry with Keel, so the kick and bass stay solid.
- **Rhythm:** **Step Current** and **Gated Tide** move in time with the track.

## Troubleshooting

| Problem | Fix |
|---|---|
| Gyre does not appear in the DAW | Make sure the whole `Gyre.vst3` *folder* is in `C:\Program Files\Common Files\VST3` (and `Gyre.clap` in `C:\Program Files\Common Files\CLAP`), then rescan as described above. |
| Windows SmartScreen warns about the installer | The installer is not yet code-signed. Click **More info**, then **Run anyway**. |
| The phasing is too thin on bass or kicks | Raise **Keel** (try 120 to 200 Hz). Everything below it stays dry. |
| The sweep is too resonant or whistles | Lower **Feedback**, or turn it negative for a hollow sound instead of a whistle. |
| Rise or Fall sounds like a normal sweep | Give the Vortex room: a **Depth** of 4 octaves or more, and a slow **Speed** (0.05 to 0.2 Hz). |
| Nothing moves | Check that **ANCHOR** is not latched, and that **Depth** is above 0 (or **Envelope** is set). |
| The phaser keeps ringing after I press stop | That is the default, so tails never cut off with a click. Turn on **Clear on Stop** on the GLOBAL page to have them fade out when you stop. |
| Synced motion does not follow the tempo in the standalone app | The app has no song tempo; set **Free Tempo** on the GLOBAL page. |
| Interface too big or too small | Drag the bottom-right corner (70% to 200%). The size is saved with your project. |

**Support:** LowKei Audio, lkshot.com
