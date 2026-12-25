# Gyre User Guide

**Phaser by LowKei Audio.** Swing it, or let it rise forever.

**A phaser with a current. Swing it, or let it rise forever.**

Gyre is a phaser from LowKei Audio. It does everything a classic phaser does (the warm studio sweep, the bouncy four-stage pedal, the throbbing vibe) and then goes further. **Rise** and **Fall** turn it into the **Vortex**, a sweep that climbs or falls endlessly and never arrives. **Keel** keeps your bass completely dry, so Gyre is safe on full mixes and 808s. Two performance buttons, **WHIRL** and **ANCHOR**, spin the current up or stop it dead for drops and transitions. **Tuned Sweep** makes the resonance land on the notes of your song's key, and **Strike** lets hits play the sweep. New in 1.2, **Twin** adds a second phaser beside or after the first, **Crown** keeps the top end dry, **Duck** steps the phaser back while the music is loud, and **Wander** lets the stages drift like old hardware.

| | |
|---|---|
| Version | 1.2.0 |
| Formats | VST3, CLAP and standalone app |
| System | Windows, 64-bit |
| Factory presets | 84 |
| Sidechain input | Yes (optional) |

## Install

1. Close your DAW and run **Gyre-1.2.0-Windows-Setup.exe**.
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
6. For a sweep that plays in key, turn on **Tuned Sweep**, set **Key** to your song and turn **Feedback** up.
7. To let your drums play the sweep, set **Strike** to **Restart** or **Throw**.
8. For a second phaser, set **Twin** to **Par** or **Ser**. To keep a vocal or drum hit clear, turn up **Duck**.

For a build-up, try *Spiral Staircase*. For pads in key, try *Singing Swell*. For a full mix, try *Sides Only Air*.

## The two views

![Pro view](images/guide-pro.jpg)


Switch views with **EASY / PRO** at the top of the window. Switching never changes the sound.

## How it works

```
Input -> Drive -> Phaser core (2-24 stages) -> Twin (optional) -> Blend with the input
                     ^          |
                     +-Feedback-+
      -> Tone -> Keel -> Crown -> Duck -> Output
```

A phaser passes your sound through a chain of **allpass stages**. Each stage shifts the phase of some frequencies without changing their level. When that shifted copy is mixed back with the original, the frequencies that end up out of phase cancel, and you hear **notches**. Sweep the stages and the notches move: that is the phaser sound. More stages make more notches. **Feedback** sends the output back into the stages, which sharpens the notches and adds resonant peaks between them.

The **Current** is what moves the notches:

- **Swing** sweeps them up and down around **Freq**, with any of eight shapes, including your own 16-step pattern.
- **Rise** and **Fall** are the **Vortex**. Three phasers run a third of a turn apart. Each one sweeps up (or down) through the range while it fades in and back out, so there is always one arriving as another leaves. The result is a sweep that rises or falls forever, the audio cousin of a barber's pole.

Two features in 1.1 change what the sweep listens to:

- **Tuned Sweep** bends the sweep so its resonance lands on the notes of a scale. Gyre works out exactly where the phaser rings for the stages, character and feedback you have chosen, and steers that peak onto each note.
- **Strike** listens for hits. Each hit can restart the sweep, play it once, or throw the notches up and let them fall back.

Four features in 1.2 shape where and when the phasing happens:

- **Twin** adds a second phaser, beside the first (Parallel) or after it (Series), with its own stages, offset and direction.
- **Crown** keeps everything above a frequency dry, as Keel does below. Together they phase only a band.
- **Duck** pulls the phaser back toward your dry sound while the music is loud, so a vocal or a drum hit stays clear.
- **Wander** lets every stage drift on its own, like the worn parts of an old pedal.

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
| **Tuned Sweep, Key, Scale** | Turn it on, set **Key** to your song's key and pick a **Scale**. The sweep now leans into those notes, and the display shows the note it is on. The more **Feedback**, the clearer the notes. |
| **Strike** | What each hit does. **Restart**: the sweep starts again. **Once**: one sweep per hit, then it waits. **Throw**: the notches jump and fall back. |
| **Listens to** | **Input**: Strike, Duck and the Envelope follow this track. **Key**: they follow the sidechain. |
| **Twin** | **Off**, **Par** (Parallel) or **Ser** (Series): adds a second phaser. Set it up on the TWIN page. |
| **Duck** | How far the phaser steps back when the music gets loud. 0% = off. |
| **Crown** | Everything above this frequency stays exactly dry, so the air and cymbals never phase. 20 kHz = off. |
| **Mix / Output** | Dry/phased blend and final level. |

The bar at the top has the **preset browser** (click the name), arrows to step through presets, **SAVE**, **A/B** with **Morph**, and the dice: **Spin**, a random but always musical current.

**Preset browser:** type to search names, categories and descriptions. Click a preset to hear it, double-click to load it and close. Click a star to add a favorite. The up and down arrow keys step through the results. Right-click the preset name for a quick menu with **Copy A to B**.

**A/B Morph:** click **B** (it starts as a copy of A), change the sound, then drag **Morph** to glide every knob between the two. Automate Morph for transitions. Switches and lists, such as Character and Stages, stay as they are in the slot you clicked last.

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
| **Crown** | The top end's Keel: everything above it stays exactly dry, 1 kHz to 20 kHz (20 kHz = off). With Keel and Crown together, only the band between them phases. |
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

### PLAY page

**Tuned Sweep**

| Control | What it does |
|---|---|
| **On, Key, Scale** | As in the Easy view. Thirteen scales, from Major and Minor to Blues, chord tones, octaves and Chromatic. **Key** belongs to your song: presets, Spin and A/B leave it as you set it. |
| **Glide** | How the sweep travels. 0% steps from note to note, 100% is a smooth sweep that only leans into the notes. Whenever the sweep stands still (a held step, or Anchor) it settles exactly on the nearest note. |
| **Feedback** | The same knob as on CORE. Tuned Sweep needs resonance: try 70% or more. |
| **The note strip** | The lit notes are the ones the sweep lands on, and the bright one is where it is now. Click a note to make it the key. |

The tuned note is the resonance nearest the centre of the sweep. More stages add other peaks around it, so 4 to 8 stages with a low **Spread** sound the most melodic. With 2 stages there is no peak to tune, so the notch is tuned instead.

**Strike**

| Control | What it does |
|---|---|
| **On each hit** | **Off**, **Restart**, **Once** or **Throw** (see the Easy view). |
| **Sensitivity** | How small a hit still counts. Turn it down if Strike fires between the beats. |
| **Throw, Fall** | Throw only: how far each hit throws the notches (up or down, to 4 octaves), and how long they take to fall back. |
| **STRIKE** | A hit by hand. Click it, automate **Strike Pad**, or play it from MIDI. It works in every mode, even with Strike off. |

**Key input and stereo**

| Control | What it does |
|---|---|
| **Listens to** | **Input** or **Key** (the sidechain), for the Envelope, Strike and Duck. With no sidechain connected they follow this track, so Sidechain presets still work. |
| **Phase on** | **Stereo**: everything. **Mid**: only the middle (voice, kick, bass). **Sides**: only the sides, with the middle untouched. Mid and Sides need a stereo sound to split. |

**MIDI**

| Control | What it does |
|---|---|
| **Anchor, Whirl, Strike** | The note that plays each pad (C1, C#1 and D1 by default, notes 36 to 38). |
| **PADS ON, HOLD / TOGGLE, channel** | Switch the pads on or off, choose whether a note holds or toggles Anchor and Whirl, and pick a channel. |
| **MIDI Learn** | Right-click any knob or performance button, choose **MIDI Learn**, then move a hardware control. **FORGET CCS** clears them all. |

MIDI settings are saved with your project, never in a preset. Gyre does not pass MIDI on.

### Connect a sidechain (Key input)

| DAW | Steps |
|---|---|
| **FL Studio** | In the Mixer, select Gyre's track, right-click the arrow under the source track and choose **Sidechain to this track**. Then open Gyre's plugin options (cog) > **Processing** and set the sidechain input to that track. |
| **Serato Studio** (2.1.2 or later) | On Gyre's FX slot, choose the deck, pad or track from the **Sidechain input** list. |
| **Ableton Live** | Open the device's sidechain section (the triangle in the title bar) and choose the source track. |

Then set **Listens to** to **Key**. The sidechain is never heard; it only drives Strike, Duck, the Envelope and the **Key Input** modulation source.

### Send MIDI to Gyre

| DAW | Steps |
|---|---|
| **FL Studio** | Open Gyre's plugin options (cog) and set a MIDI **Input port**. Add a **MIDI Out** channel with the same port number. Its notes play the pads and its controllers work with MIDI Learn. |
| **Ableton Live** | On a MIDI track, set **MIDI To** to Gyre's track, then choose **Gyre** in the list below it. |
| **Serato Studio** | Serato Studio does not send MIDI to effects. Use the on-screen buttons, or automate **Anchor**, **Whirl** and **Strike Pad**. |

### TWIN page

**Twin**

| Control | What it does |
|---|---|
| **Twin** | **Off**: one phaser, exactly as before. **Parallel**: a second phaser runs beside the first, and the two are mixed, like two pedals side by side. **Series**: the second phaser phases the already phased sound, for deeper, busier notches. |
| **Stages** | The twin's own stage count, 2 to 24. A 4-stage pedal next to a 12-stage studio phaser is a classic pair. |
| **Offset** | How far above or below the main phaser the twin sits, in octaves (-3 to +3). |
| **Direction** | **Same**: the twin sweeps with the main phaser. **Mirror**: it sweeps the other way, so the two sets of notches pass through each other. |
| **Twin Mix** | How much of the twin you hear (Parallel), or how much it phases the sound (Series). |

The twin follows everything the main phaser does: Swing, the Vortex, the step pattern, Tuned Sweep, Strike, ANCHOR and WHIRL. It uses its own random component tolerances, so it never sounds like a copy.

**Wander**

| Control | What it does |
|---|---|
| **Wander** | Each stage drifts slowly on its own, the way worn parts do in old hardware, so the sweep never quite repeats. 0% = off. |
| **Speed** | How fast the parts drift, 0.03 to 2 Hz. |

Wander follows the **Random Seed** on the GLOBAL page: the same seed drifts the same way every time you play.

**Duck**

| Control | What it does |
|---|---|
| **Duck** | How far the phaser steps back, toward your dry sound, when the music is loud. |
| **Threshold** | How loud the music must be before Duck starts. It is fully ducked 12 dB above this. |
| **Release** | How quickly the swirl comes back after the music gets quiet. |
| **The meter** | How far it is ducking right now. |

Duck listens to the same sound as Strike and the Envelope: this track, or the sidechain when **Listens to** is set to **Key** on the PLAY page. With **Key**, your kick can duck the phaser on another track.

### MOD page

Two LFOs (seven shapes each, free or synced), the **Envelope** follower, **Drift** (random, stepped to gliding) and a 16-slot **modulation matrix**. Sources: LFO 1, LFO 2, Envelope, Drift, **Current** (Gyre's own sweep, so you can make other controls move with the notches), the four macros, **Key Input** (the level of the sidechain) and **Strike** (jumps on each hit, then falls). Twin Offset, Twin Mix, Crown, Duck, Wander and its Speed can all be modulated too. Right-click any knob to modulate it from a source, assign it to a macro, remove its modulation, or learn a MIDI control. Modulated knobs show their range and their live position.

### GLOBAL page

Input and Output levels, Mix, Width, Bass Mono, **Delta** (hear only what Gyre adds), the **Safety Limiter** (on by default; holds -0.3 dBFS), **Whirl** spin-up time and depth, **Free Tempo** for the standalone app, the **Random Seed** (same seed = same component tolerances and random patterns every time), and **Clear on Stop**. With Clear on Stop off (the default), the feedback tails keep ringing when your DAW stops, seeks or loops. With it on, they fade out smoothly when you stop (about 80 ms). Presets, Spin and A/B leave this switch as it is, and your project remembers it.

## Try this

- **Pads in key:** load **Singing Swell**, set **Key** to your song, and hold a chord.
- **A hidden melody:** load **Pentatonic Steps**, then redraw the bars on the MOTION page. Every bar lands on a note of the scale.
- **Snare throws:** **Snare Throw** on a drum bus phases each hit and gets out of the way.
- **Kick moves the pad:** load **Kick Throw** on a pad and send your kick to the Key input.
- **A whole mix:** **Sides Only Air** adds movement at the edges and leaves the voice, kick and bass alone.
- **Two pedals at once:** **Twin Pedals** runs a second phaser an octave up, sweeping the other way. Try **Stacked Twelve** for the deep series sound.
- **Both directions:** **Up and Down Vortex** rises on one phaser and falls on the other, forever.
- **Vocals that stay clear:** **Ducked Vocal Swirl** steps back while the vocal sings and swirls into the gaps.
- **Kick ducks the phaser:** load **Kick Ducks Phaser** and send your kick to the Key input.
- **Only the mids:** **Band Phaser** keeps the bass dry below Keel and the air dry above Crown.
- **Old hardware:** **Old Pedal** and **Dusty Studio** drift like worn parts, so no two sweeps are the same.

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
| Cymbals and air sound phased, or the top end gets harsh | Lower **Crown** (try 6 to 10 kHz). Everything above it stays dry. |
| Duck does nothing | Lower **Threshold** on the TWIN page until its meter moves. If **Listens to** is on **Key**, check that the sidechain is playing. |
| Twin in Series whistles or is too busy | Lower **Twin Mix** or **Feedback**, use fewer twin **Stages**, or switch to **Parallel**. |
| The phasing is too thin on bass or kicks | Raise **Keel** (try 120 to 200 Hz). Everything below it stays dry. |
| The sweep is too resonant or whistles | Lower **Feedback**, or turn it negative for a hollow sound instead of a whistle. |
| Rise or Fall sounds like a normal sweep | Give the Vortex room: a **Depth** of 4 octaves or more, and a slow **Speed** (0.05 to 0.2 Hz). |
| Nothing moves | Check that **ANCHOR** is not latched, that **Depth** is above 0 (or **Envelope** is set), and that Strike is not on **Once** (it waits for a hit). |
| Tuned Sweep does not sound tuned | Raise **Feedback** to 70% or more, lower **Spread**, use 4 to 8 stages and check **Key**. A lower **Glide** makes the notes clearer. |
| Strike fires too often, or not at all | Change **Sensitivity** on the PLAY page. If **Listens to** is on **Key**, check that the sidechain is playing (the PLAY page shows its level). |
| Morph does nothing | Click **B** and change the sound first, so there is something to morph to. |
| The Key input or MIDI is missing after an update | Rescan your plugins. In a project saved with an older version, remove Gyre and add it again if the sidechain is still not offered. |
| The phaser keeps ringing after I press stop | That is the default, so tails never cut off with a click. Turn on **Clear on Stop** on the GLOBAL page to have them fade out when you stop. |
| Synced motion does not follow the tempo in the standalone app | The app has no song tempo; set **Free Tempo** on the GLOBAL page. |
| Interface too big or too small | Drag the bottom-right corner (70% to 200%). The size is saved with your project. |

**Support:** LowKei Audio, lkshot.com
