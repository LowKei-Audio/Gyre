# GYRE

**A phaser with a current. Swing it, or let it rise forever.**

Gyre is a phaser from LowKei Audio. It does everything a classic phaser does (the warm studio sweep, the bouncy four-stage pedal, the throbbing vibe) and then goes further. **Rise** and **Fall** turn it into the **Vortex**, a sweep that climbs or falls endlessly and never arrives. **Keel** keeps your bass completely dry, so Gyre is safe on full mixes and 808s. Two performance buttons, **WHIRL** and **ANCHOR**, spin the current up or stop it dead for drops and transitions. **Tuned Sweep** makes the resonance land on the notes of your song's key, and **Strike** lets hits play the sweep. New in 1.2, **Twin** adds a second phaser beside or after the first, **Crown** keeps the top end dry, **Duck** steps the phaser back while the music is loud, and **Wander** lets the stages drift like old hardware.

- **Formats:** VST3 and CLAP (Windows), plus a Windows standalone app. AU is added automatically if built on a Mac.
- **Hosts:** Serato Studio, FL Studio and Ableton Live load the VST3. FL Studio, Bitwig Studio and Reaper also load the CLAP.
- **Views:** **Easy** (every preset playable in seconds) and **Pro** (the core, motion, step pattern, Tuned Sweep, Strike, sidechain, MIDI, Twin, Duck, Wander, modulation matrix and global settings).
- **Presets:** 84 factory presets in 15 categories, each with its four macros assigned.
- **Version:** 1.2.0

**1.2.0** adds Twin (a second phaser in parallel or series), Crown (the top end stays dry), Duck (the phaser steps back while the music is loud, from this track or the sidechain), Wander (stages that drift like old hardware), a TWIN page in the Pro view, a Twin, Duck and Crown row in the Easy view, and 20 new presets in two new categories, Twin and Vintage, plus seven new Mix Tools. All 64 earlier presets sound exactly as they did in 1.1.0, sample for sample, and projects made with earlier versions open with every new feature off.

**1.1.0** added Tuned Sweep, Strike, a Key (sidechain) input, Mid/Side phasing, A/B Morph, MIDI Learn and MIDI pads, a searchable preset browser with favorites, and 20 new presets. All 44 earlier presets sound exactly as they did in 1.0.1, sample for sample, and projects made with earlier versions open with every new feature off. Because Gyre now has a sidechain and a MIDI input, **rescan your plug-ins once** after updating.

---

## Install (Windows)

1. Download **Gyre-1.2.0-Windows-Setup.exe** from the repository's **Releases** page.
2. Run it and choose **VST3 and CLAP plug-ins and standalone app** or **Plug-ins only**. The installer places the VST3 in `C:\Program Files\Common Files\VST3` and the CLAP in `C:\Program Files\Common Files\CLAP`, the standard folders every supported DAW scans, and adds Start menu shortcuts for the app and this guide.
3. Rescan in your DAW:

| DAW | Steps |
|---|---|
| **Serato Studio** | Setup (cog icon) > **Plugins**. Enable **Default VST Folder**, then click **Scan**. Turn on **Show FX Panel** for a deck or track, choose **Plugins > All Effects** in the Library panel, and drag Gyre onto an FX slot. |
| **FL Studio** | Options > File settings > **Manage plugins**. Click **Find installed plugins** with **Verify plugins** ticked. Gyre appears under Plugin database > Installed > Effects > New. Versions of FL Studio with CLAP support list both a VST3 and a CLAP entry; either works, so use one per project. |
| **Ableton Live** | Options > Preferences > **Plug-Ins**. Turn **Use VST3 Plug-In System Folders** on, then click **Rescan** (hold **Alt** while clicking for a full rescan). Gyre appears under **Plug-Ins** in the browser. |

**Uninstall:** Windows Settings > Apps > Installed apps > **Gyre** > Uninstall. This removes the plug-ins and the app. Your saved presets in `Documents\Gyre\Presets` are kept.

**Manual install (no installer):** download **Gyre-Windows-x64** from the latest green **Build** run on the **Actions** tab, then copy the whole **`Gyre.vst3`** folder (not just the file inside it) to `C:\Program Files\Common Files\VST3`, and **`Gyre.clap`** to `C:\Program Files\Common Files\CLAP` (create the folder if it does not exist).

**Standalone app:** open **Gyre** from the Start menu. Click **Options > Audio/MIDI Settings** to pick your audio interface and input. With no host, synced motion follows the **Free Tempo** setting on the GLOBAL page.

No Visual C++ Redistributable is needed; the runtime is built in.

---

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

---

## Easy view: play it in ten seconds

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

---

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
| **FL Studio** | In the Mixer, select Gyre's track, right-click the arrow under the source track and choose **Sidechain to this track**. Then open Gyre's plug-in options (cog) > **Processing** and set the sidechain input to that track. |
| **Serato Studio** (2.1.2 or later) | On Gyre's FX slot, choose the deck, pad or track from the **Sidechain input** list. |
| **Ableton Live** | Open the device's sidechain section (the triangle in the title bar) and choose the source track. |

Then set **Listens to** to **Key**. The sidechain is never heard; it only drives Strike, Duck, the Envelope and the **Key Input** modulation source.

### Send MIDI to Gyre

| DAW | Steps |
|---|---|
| **FL Studio** | Open Gyre's plug-in options (cog) and set a MIDI **Input port**. Add a **MIDI Out** channel with the same port number. Its notes play the pads and its controllers work with MIDI Learn. |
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

---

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

---

## Tips for DJs (Serato Studio)

- **Drop trick:** set ANCHOR to **LATCH**, drop the anchor on the last beat before the drop, and lift it on the one.
- **Build-ups:** **Spiral Staircase** rises for four bars, locked to the tempo. For a faster build, hold **WHIRL** on any preset.
- **Full mixes:** **Bus Motion** and **808 Safe Swirl** keep the low end dry with Keel, so the kick and bass stay solid.
- **Rhythm:** **Step Current** and **Gated Tide** move in time with the track.

---

## Building from source

Requirements: CMake 3.22+, plus Visual Studio 2022 or newer (Windows), Xcode (macOS), or GCC/Clang (Linux). JUCE 9.0.3, clap-juce-extensions and Catch2 are downloaded automatically.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target Gyre_VST3 Gyre_CLAP Gyre_Standalone
```

The plugins are written to `build/src/Gyre_artefacts/Release/VST3/` and `.../Release/CLAP/`, and the app to `.../Release/Standalone/`. Add `-DGYRE_BUILD_CLAP=OFF` to skip CLAP. Builds never copy into system folders on their own.

To build the installer locally, install [Inno Setup 6](https://jrsoftware.org/isinfo.php), then from the repository root:

```
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DAppVersion=1.2.0 /DBuildDir=..\build installer\Gyre.iss
```

The installer is written to `installer\Output\`. To publish a release, either push a tag such as `v1.2.0` (it must match the version in `CMakeLists.txt`), or push the commit to the `release` branch: CI builds and verifies it, then creates the `v<version>` tag and the GitHub Release itself (it refuses a version that is already released).

### Verification

The **Build** workflow runs on pushes to `dev` and `release`, on version tags and on demand. A run only passes if all of the following pass:

| Check | What it proves |
|---|---|
| DSP tests (`gyre_tests`) | With no feedback the stages are a true allpass; the response the UI draws matches the audio to within 0.75 dB; four equal stages put notches deeper than 30 dB exactly where the theory says; Inverse turns them into peaks and Vibrato keeps the level; maximum feedback through 24 stages with full drive stays bounded and rings out, for every character; the Vortex weights always sum to one; Keel keeps the bass exactly dry; Anchor freezes the sweep and Whirl spins it up (never past 20 Hz); a synced sweep glides back onto the grid after Whirl; the step pattern plays its values; the limiter holds its ceiling; CPU with 24 stages in the Vortex (about 5% of one core measured). Static regression tests: stage count, character and blend changes, Swing to Vortex, the Vortex wrap, Keel and Bass Mono switching are all click-free, and the Current stays continuous across sync, division and Anchor changes. Since 1.1: the tuned resonance lands within 1 cent of the note over 1,320 combinations of character, stages, feedback, blend and pitch; a held sweep settles on a scale note; Strike fires once per hit; Restart and Once are eased and land where they should. Since 1.2: with Twin, Crown, Duck and Wander at their defaults the sound is bit-exact; Twin is safe at 24 + 24 stages and full feedback (peak 0.69 dBFS); Crown keeps a 10 kHz tone within 0.05 dB of dry, and with Keel only the band between them phases; Duck at 100% returns the input exactly; Wander is repeatable for a seed and glides back to exactly off. |
| State checks (`gyre_check state`) | Save/restore of parameters, steps and the matrix (byte-identical on reload); Whirl and the macros reaching the engine; Anchor holding the sweep in the real processor; undo; 25 random patches all safe; preset data integrity. |
| Play checks (`gyre_check play`) | Key input off, mono and stereo: eight kicks give eight strikes and the key is never heard; Mid leaves the sides untouched and Sides leaves the middle untouched; Drone Tuner rings on a note of the key; Morph is exactly A at 0% and B at 100%; MIDI Learn and the pads; everything restored by a project, and a 1.0.1 project opening with every new feature off. Since 1.2: a 1.1 project opens with Twin, Crown, Duck and Wander off, and Duck follows the Key input (kicks on the sidechain bring a phased tone back to within 0.5 dB of dry). |
| Hosted VST3 (`gyre_check host`) | The built VST3 loaded in a host: a controller learned in the session moves its knob, and kicks on the sidechain change the sound. |
| Static check (`gyre_check static`) | No clicks or static, measured on the real plug-in over a held tone: every factory preset, six Spin patches, A/B and a project load switched while playing (never sharper than either sound on its own); every preset through a loop wrap and a restart over sound; ANCHOR and WHIRL pressed and released on every preset; a sound change complete within 64 ms (50.7 ms measured). Since 1.0.1 it also plays every preset through a host reset (tails ring on, compared with the same moment without one), KILL, and a reset and a transport stop with Clear on Stop (fade, clear and back in within 96 ms; 81.3 ms measured); Gyre 1.0.0 fails it (all 44 presets, up to 508x). Since 1.1 it also hits STRIKE on every preset, jumps every knob and switch end to end on four different sounds, and jumps Morph between six pairs of presets. Since 1.2 the knob and switch jumps also run on Twin Parallel, Twin Series and a ducked sound (616 jumps, none clicks), and switching Twin, Crown and Duck on and off is click-free. |
| Preset check (`gyre_check presets`) | Every factory preset as saved, with Whirl engaged and with all four macros at 100%: finite, under the ceiling, within a sane level of dry, with decaying tails. |
| pluginval, strictness 10 | State save/restore, automation, thread safety, parameter fuzzing and bus layouts. |
| Steinberg VST3 validator | Official VST3 conformance. |
| clap-validator | Official CLAP conformance. |

Each check posts its headline result as a note on the run page. The run also uploads Windows-rendered screenshots of every page and the pluginval logs.

### Project layout

```
src/dsp/            Signal processing, plain C++ (no framework), fully unit-tested
                    Phaser (allpass core, characters, response), Current (the
                    sweep clock), Tuner (Tuned Sweep), Strike (hit detection), GyreEngine (cores, Vortex, blend, tone, Keel),
                    mod sources and the output stage
src/presets/        84 factory presets, macro kit, preset manager and randomizer
src/ui/             Look and feel, controls, the live gyre, step editor, Easy / Pro views
src/Parameters*     Every parameter defined once in a table
src/Plugin*.cpp     JUCE processor (control blocks, matrix, Whirl, Vortex) and editor
src/state/          Click-free sound changes, thread-safe state, MIDI Learn and the MIDI
                    pads (LowKei Audio family)
tests/              Catch2 DSP and static (click) regression tests
tools/Check.cpp     Headless state, play and hosted-VST3 checks, preset audio check,
                    static (click) check
                    and UI snapshots
tools/make_docs.py  Regenerates README.txt and docs/README.pdf
installer/          Inno Setup script for the Windows installer (built by CI)
resources/fonts/    Embedded Barlow Semi Condensed (SIL OFL 1.1)
```

---

## Licensing notes (before selling)

- **JUCE:** built with JUCE 9 under its free *Starter* licence, which covers commercial sales up to **US $20,000** of revenue in any 12-month period. Above that, a paid JUCE licence is required. Check the current terms at juce.com before launch.
- **CLAP and clap-juce-extensions:** MIT licence.
- **VST3 SDK:** MIT licence. VST is a registered trademark of Steinberg Media Technologies GmbH. Keep "VST" out of the product and company name.
- **Font:** Barlow Semi Condensed, SIL Open Font License 1.1 (`resources/fonts/OFL-Barlow.txt`). Embedding in a commercial plugin is permitted.
- **Plugin identity:** company "LowKei Audio", manufacturer code `Lwka`, plugin code `Gyre`, CLAP ID `com.lowkeiaudio.gyre`. These are stored in every DAW project that uses the plugin, so never change them after release.
- **Name:** no trademark search has been done on "Gyre" yet. Do one before selling.
- **Code signing:** the installer is not code-signed yet (planned once a certificate is in place).

---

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
| The Key input or MIDI is missing after an update | Rescan your plug-ins. In a project saved with an older version, remove Gyre and add it again if the sidechain is still not offered. |
| The phaser keeps ringing after I press stop | That is the default, so tails never cut off with a click. Turn on **Clear on Stop** on the GLOBAL page to have them fade out when you stop. |
| Synced motion does not follow the tempo in the standalone app | The app has no song tempo; set **Free Tempo** on the GLOBAL page. |
| Interface too big or too small | Drag the bottom-right corner (70% to 200%). The size is saved with your project. |
