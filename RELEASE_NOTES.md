## Gyre 1.0.1

A fix release: no more static when your DAW stops, seeks or loops.

### Fixed

- **The tails ring on through stop, seek and loop.** Hosts reset a plug-in at those moments, often while Gyre's feedback is still ringing (Serato Studio does this on every loop restart). Gyre used to clear its stages right there, which made a loud click. Now the tails ring out naturally.

### New

- **Clear on Stop** (GLOBAL page, Tempo & Random). Turn it on if you would rather the tails fade out when you press stop. It fades to your dry signal, clears every stage and fades back in, all within about 80 ms. Presets, Spin and A/B leave it as it is, and your project remembers it.

### Your projects

Every sound is unchanged: all 44 factory presets render sample for sample identically to 1.0.0. Projects made with earlier versions open with Clear on Stop off.

### Install

Download **Gyre-1.0.1-Windows-Setup.exe** below and run it. It installs the VST3, the CLAP and the standalone app, and replaces the earlier version in place. Then rescan plugins in your DAW.
