# GYRE

**A phaser with a current. Swing it, or let it rise forever.**

Gyre is a phaser from LowKei Audio. It does everything a classic phaser does (the warm studio sweep, the bouncy four-stage pedal, the throbbing vibe) and then goes further. **Rise** and **Fall** turn it into the **Vortex**, a sweep that climbs or falls endlessly and never arrives. **Keel** keeps your bass completely dry, so Gyre is safe on full mixes and 808s. Two performance buttons, **WHIRL** and **ANCHOR**, spin the current up or stop it dead for drops and transitions.

- **Formats:** VST3 and CLAP (Windows), plus a Windows standalone app. AU is added automatically if built on a Mac.
- **Hosts:** Serato Studio, FL Studio and Ableton Live load the VST3. FL Studio, Bitwig Studio and Reaper also load the CLAP.
- **Views:** **Easy** (every preset playable in seconds) and **Pro** (the core, motion, step pattern, modulation matrix and global settings).
- **Presets:** 44 factory presets in 9 categories, each with its four macros assigned.
- **Version:** 1.0.1

**1.0.1** removes the static heard when your DAW stops, seeks or loops while Gyre is ringing. Hosts reset a plug-in at those moments (Serato Studio does it on every loop restart), and Gyre used to clear its stages and feedback right there, which made a loud click. Now the tails ring on naturally. If you would rather they fade out when you press stop, turn on the new **Clear on Stop** switch on the GLOBAL page. Every preset sounds exactly as it did in 1.0.0, and your projects and presets are unchanged.

---

## Install (Windows)

1. Download **Gyre-1.0.1-Windows-Setup.exe** from the repository's **Releases** page.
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
Input -> Drive -> Phaser core (2-24 stages) -> Blend with the input -> Tone -> Keel -> Output
                     ^          |
                     +-Feedback-+
```

A phaser passes your sound through a chain of **allpass stages**. Each stage shifts the phase of some frequencies without changing their level. When that shifted copy is mixed back with the original, the frequencies that end up out of phase cancel, and you hear **notches**. Sweep the stages and the notches move: that is the phaser sound. More stages make more notches. **Feedback** sends the output back into the stages, which sharpens the notches and adds resonant peaks between them.

The **Current** is what moves the notches:

- **Swing** sweeps them up and down around **Freq**, with any of eight shapes, including your own 16-step pattern.
- **Rise** and **Fall** are the **Vortex**. Three phasers run a third of a turn apart. Each one sweeps up (or down) through the range while it fades in and back out, so there is always one arriving as another leaves. The result is a sweep that rises or falls forever, the audio cousin of a barber's pole.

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
| **Mix / Output** | Dry/phased blend and final level. |

The bar at the top has the preset browser (click the name for a categorised menu, or use the arrows), **SAVE**, **A/B** compare (right-click to copy), and the dice: **Spin**, a random but always musical current.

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
"C:\Program Files (x86)\Inno Setup 6\ISCC.exe" /DAppVersion=1.0.1 /DBuildDir=..\build installer\Gyre.iss
```

The installer is written to `installer\Output\`. To publish a release, either push a tag such as `v1.0.1` (it must match the version in `CMakeLists.txt`), or push the commit to the `release` branch: CI builds and verifies it, then creates the `v<version>` tag and the GitHub Release itself (it refuses a version that is already released).

### Verification

The **Build** workflow runs on pushes to `dev` and `release`, on version tags and on demand. A run only passes if all of the following pass:

| Check | What it proves |
|---|---|
| DSP tests (`gyre_tests`) | With no feedback the stages are a true allpass; the response the UI draws matches the audio to within 0.75 dB; four equal stages put notches deeper than 30 dB exactly where the theory says; Inverse turns them into peaks and Vibrato keeps the level; maximum feedback through 24 stages with full drive stays bounded and rings out, for every character; the Vortex weights always sum to one; Keel keeps the bass exactly dry; Anchor freezes the sweep and Whirl spins it up (never past 20 Hz); a synced sweep glides back onto the grid after Whirl; the step pattern plays its values; the limiter holds its ceiling; CPU with 24 stages in the Vortex (about 5% of one core measured). Static regression tests: stage count, character and blend changes, Swing to Vortex, the Vortex wrap, Keel and Bass Mono switching are all click-free, and the Current stays continuous across sync, division and Anchor changes. |
| State checks (`gyre_check state`) | Save/restore of parameters, steps and the matrix (byte-identical on reload); Whirl and the macros reaching the engine; Anchor holding the sweep in the real processor; undo; 25 random patches all safe; preset data integrity. |
| Static check (`gyre_check static`) | No clicks or static, measured on the real plug-in over a held tone: every factory preset, six Spin patches, A/B and a project load switched while playing (never sharper than either sound on its own); every preset through a loop wrap and a restart over sound; ANCHOR and WHIRL pressed and released on every preset; a sound change complete within 64 ms (50.7 ms measured). Since 1.0.1 it also plays every preset through a host reset (tails ring on, compared with the same moment without one), KILL, and a reset and a transport stop with Clear on Stop (fade, clear and back in within 96 ms; 81.3 ms measured); Gyre 1.0.0 fails it (all 44 presets, up to 508x). |
| Preset check (`gyre_check presets`) | Every factory preset as saved, with Whirl engaged and with all four macros at 100%: finite, under the ceiling, within a sane level of dry, with decaying tails. |
| pluginval, strictness 10 | State save/restore, automation, thread safety, parameter fuzzing and bus layouts. |
| Steinberg VST3 validator | Official VST3 conformance. |
| clap-validator | Official CLAP conformance. |

Each check posts its headline result as a note on the run page. The run also uploads Windows-rendered screenshots of every page and the pluginval logs.

### Project layout

```
src/dsp/            Signal processing, plain C++ (no framework), fully unit-tested
                    Phaser (allpass core, characters, response), Current (the
                    sweep clock), GyreEngine (cores, Vortex, blend, tone, Keel),
                    mod sources and the output stage
src/presets/        44 factory presets, macro kit, preset manager and randomizer
src/ui/             Look and feel, controls, the live gyre, step editor, Easy / Pro views
src/Parameters*     Every parameter defined once in a table
src/Plugin*.cpp     JUCE processor (control blocks, matrix, Whirl, Vortex) and editor
src/state/          Click-free sound changes and thread-safe state (LowKei Audio family)
tests/              Catch2 DSP and static (click) regression tests
tools/Check.cpp     Headless state checks, preset audio check, static (click) check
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
| The phasing is too thin on bass or kicks | Raise **Keel** (try 120 to 200 Hz). Everything below it stays dry. |
| The sweep is too resonant or whistles | Lower **Feedback**, or turn it negative for a hollow sound instead of a whistle. |
| Rise or Fall sounds like a normal sweep | Give the Vortex room: a **Depth** of 4 octaves or more, and a slow **Speed** (0.05 to 0.2 Hz). |
| Nothing moves | Check that **ANCHOR** is not latched, and that **Depth** is above 0 (or **Envelope** is set). |
| The phaser keeps ringing after I press stop | That is the default, so tails never cut off with a click. Turn on **Clear on Stop** on the GLOBAL page to have them fade out when you stop. |
| Synced motion does not follow the tempo in the standalone app | The app has no song tempo; set **Free Tempo** on the GLOBAL page. |
| Interface too big or too small | Drag the bottom-right corner (70% to 200%). The size is saved with your project. |
