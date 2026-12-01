# Undae Sonicae

A pattern-based DAW: a step-sequencer rack, piano roll, song arranger and mixer, with its own synth, sampler, seven
experimental instruments and about sixty built-in effects, plus VST2, VST3 and Audio Unit plug-ins on the desktop. It runs on Windows, macOS, Linux and
Android from one C++ / JUCE code base (`cpp/`), and every platform opens the same project files (`.undae.json`).

The original web edition (JavaScript and Web Audio, with Electron and Capacitor shells) was removed on 2026-11-30; it
is still in the git history before that date.

## Download

Ready-made builds are on the [Releases page](https://github.com/izpiritu99/undae-sonicae/releases): a Windows
installer and portable zip, a macOS `.dmg` (Intel and Apple Silicon), a Linux AppImage and `.deb`, and an Android APK.
Each release lists how to open the files on each system (the Windows and Mac builds are not code-signed, so both systems
ask once).

## Build it yourself

| Platform | How | Needs |
| --- | --- | --- |
| Windows | `cpp\build-win.bat` → `cpp\build\UndaeSonicae_artefacts\Release\Undae Sonicae.exe` | Visual Studio 2022 or its Build Tools ("Desktop development with C++") |
| macOS | `cpp/build-mac.sh` → `cpp/dist/Undae-Sonicae-<version>-mac.dmg` (universal: Apple Silicon and Intel, macOS 11+) | Xcode command line tools, `brew install cmake ninja lame` |
| macOS without a Mac | Push to GitHub: `.github/workflows/mac.yml` builds, tests and uploads the `.dmg` on an Intel Mac | A GitHub repository |
| A release | Actions › Release › Run workflow (or `gh workflow run release.yml -f version=0.5.3`): Windows installer and zip, Mac `.dmg`, Linux AppImage and `.deb`, published as release `v<version>`; `platforms=windows` (etc.) rebuilds only some | A GitHub repository |
| Linux | `cmake -S cpp -B cpp/build -G Ninja -DCMAKE_BUILD_TYPE=Release && cmake --build cpp/build`; `sh cpp/package.sh` makes a `.deb` and an AppImage | gcc or clang, CMake, Ninja, JUCE's Linux packages |
| Android | Projucer writes `cpp/Builds/Android` from `cpp/UndaeSonicae.jucer`, then `gradlew assembleRelease` | Android Studio (SDK, NDK, JDK) |

Every build needs JUCE 8.0.15 with the project's patch in `cpp/third_party/JUCE`: it is not in the repository. Clone the
`8.0.15` tag there and apply `cpp/patches/juce-android.patch`, or unzip the patched copy if you have one. Details, and
the command-line tools (`undae-render`, `undae-selftest`, `undae-plugtest`, …), are in [cpp/README.md](cpp/README.md).

Opening a Mac build on another Mac: it is signed ad hoc, not notarised, so macOS blocks it the first time. Open
**System Settings › Privacy & Security** and click **Open Anyway** once.

## What's in it

- **Rack**: channel rack and step sequencer, per-step velocity, swing, fill / Euclidean / shift / randomise, pattern
  lengths in beats, row views (steps, notes, waveform).
- **Piano Roll**: draw, select, slice, erase and more; velocity lane; snap with triplets; scale highlight and lock;
  ghost notes; quantise, legato, chop, arpeggiate, strum, humanise; slides; loops.
- **Song**: pattern and audio clips on the same tracks, automation clips that sit on the tracks and move, cut, copy, paste and mute like patterns (draw them or record fader moves),
  arrangements (chunks) that can each keep their own mixer and switch while playing, three- and four-point source /
  destination editing of takes, and a video window for scoring (Windows, macOS).
- **Mixer**: master, insert and send buses with free routing (drawn as patch cables), a back panel for patching sends
  and side-chain keys with cables, a cross-fader (buses on side A or B), side chains and the peak controller (ducking);
  per-bus effect chains with bypass and reordering, effect categories and ready-made chains (vocal strip, drum bus,
  mastering and more).
- **Universal modulation**: LFOs (free or synced), envelope followers, MIDI controllers, velocity and step sequences
  that move any knob or fader (levels, pans, effect and plug-in parameters), each target with its own depth;
  right-click a control › Modulate with…, and the Instrument view’s Modulation page.
- **Mastering page**: an album of songs in order, one mastering chain, loudness matching (LUFS) and a ceiling, exported
  as WAV or FLAC with tags.
- **Your actions and scripts**: named sequences of commands, or JavaScript over the project, each on its own key.
- **Analog emulations**: tape machine, opto / bus (VCA) / FET compressors, spring and plate reverbs, passive EQ.
- **Graphical EQ**: the Parametric EQ and EQ show their response curve over the live spectrum; drag the numbered
  bands (frequency and gain), wheel for width or slope, right-click a band for its menu.
- **Built-in effects**: EQ, parametric and dynamic EQ, filter, auto-filter, compressor, multiband, limiter, gate,
  transient shaper, de-esser, saturator, distortion, amp, lo-fi, bitcrush, reverb, Vault (FDN) reverb, IR reverb,
  delays (plain, tempo, multi-tap), chorus, ensemble, phaser, flanger, rotary speaker, auto-pan, trance gate, ring mod,
  frequency shifter, pitch shifter, pitch correction, doubler, vocoder, glitch, scratch, spectral gate, sub enhancer,
()=>`  stereo width, utility, test tone, and meters (spectrum, scope, tuner, LUFS, true peak).
- **Experimental & glitch effects**: tape mangler (a deliberately broken tape machine), twin shifter (two pitch or
  through-zero frequency shifters, double tracking to spectral mangling), grain plotter (granular players following drawn
  paths), drone mesh (frequency shifter and ladder filter in feedback, reverb, a 3D morph), band destroyer (two stacked
  distortions in each of four bands), spectral shaper (phase vocoder: blur, freeze, pitch, cross with another bus), pitch
  delay trio, spectral bands (per-band spectral delays), shifter echo (a frequency shifter inside a delay's feedback)
  and band grains (multiband granular clouds).`
- **Instruments**: a synth with three oscillators, wavetables, physical models (plucked string, struck bar / glass /
  bell), filters, envelopes, LFOs and a mod matrix, and 40+ original presets; a sampler with granular mode, multi-sample
  zones (round robin), a beat slicer and choke groups; an arpeggiator / step sequencer and a MIDI transformer (key
()=>`  range for splits, transpose, velocity curve) on any instrument. Grow makes eight mutated branches of a synth patch,
  or breeds patches towards a sound you choose.
- **Experimental instruments** (Rack › + Channel): Attractor (chaotic oscillators: Rossler, Lorenz, a driven Duffing
  spring, with AM / FM), Resonator (bowed string, blown pipe and struck metal models with a body and filter), Partials
  (additive resynthesis of any sound, each partial bent and placed in space), Image synth (pictures played as wavetables,
  spectra or raw data; draw on them or drop one in), Goo drums (drum sounds blended by a stirred fluid), Handheld chip
  (the sound chip of a 1989 handheld console, at register level) and FM chip (a 16-bit console's four-operator FM chip,
  computed as the chip does).`
- **Plug-ins**: VST2 and VST3 on Windows and Linux, Audio Units, VST3 and VST2 on macOS (see Known limits), from the
  standard folders and any you add in Settings › Plug-ins. Each runs in a separate host process, so a crashing plug-in
  cannot take a song down. Settings › Plug-ins › “Share this computer's plug-ins” (Windows, Linux, macOS) lets the
  Android app, or the app on another computer, use this computer's plug-ins over Wi-Fi with a 6-digit pairing code;
  the other side enters the address and code under “Use plug-ins from another computer”.
- **Sound Design**: build one-shot sounds and send them to the rack. **Audio Lab**: key, tempo, audio to notes.
  **Library**: the 808 and Studio kits, stock sounds, your imports.
- **Recording and MIDI**: audio and MIDI recording lined up with what you heard (the device's delay is taken off), loop record, blend or replace recorded notes, input monitoring,
  a metronome that stays out of microphone takes (or plays on its own headphone outputs), MIDI keyboards (notes, pitch
  bend, controllers), one-click Link mode to map any control to a controller knob, an on-screen and a typing keyboard,
  `.mid` import and export.
- **Export**: WAV, FLAC, Ogg Vorbis and MP3 (through LAME), at 16 / 24 / 32-bit and 44.1 to 96 kHz.
- **Workspace**: up to four decks of views, each switchable, and floating decks; 8 themes, custom accent, background
  photo with dimming and deck transparency, interface size, density; rebindable hotkeys; undo / redo, autosave,
  backups, project templates.

## Known limits

- **macOS** is new: it builds and passes its tests on GitHub's Intel Mac, but has not yet been tried by a person on a
  real Mac (sound, recording, plug-in editor windows). Intel-only plug-ins on Apple Silicon run in a second host under
  Rosetta; that path is untested.
- **Windows**: no CLAP plug-ins yet; no ASIO driver (Windows Audio in Exclusive or Low Latency mode is used for low
  delay). A self-built copy needs `libmp3lame.dll` next to the app for MP3 export (the release includes it).
- **Android**: no desktop plug-ins (the platform cannot load them; Settings › Plug-ins › “Use plug-ins from another
  computer” borrows a computer's over Wi-Fi when that computer shares them) and no MP3 export yet.
- **Linux**: Windows VST plug-ins run through Wine.
- Plug-in latency and the pitch correction's latency are not compensated yet, so such a track sits slightly late.
- Audio to MIDI is reliable for one note at a time (voice, bass, lead); chord mode is best-effort.
- One tempo and one time signature per project.

## Layout

```
cpp/                 the app (see cpp/README.md)
  src/engine/        sound engine, project model, plug-in host client
  src/app/           the app's window and views
  src/pluginhost/    undae-pluginhost: AU / VST3 / VST2 host (macOS)
  src/render/        command-line tools: render, compare, self-test, plug-in test
native/              plug-in hosts for Linux (host.c: CLAP, VST3) and Windows (win/vsthost.c: VST2, VST3), PROTOCOL.md
art/                 logo sources, the app icons and the wordmark (cutout.py makes the PNGs)
.github/workflows/   the macOS test build and the release build on GitHub Actions
installer/           Windows installer script (Inno Setup) and the release notes
HANDOVER.md          detailed working notes: state, plans, platform specifics
```

## License

JUCE is dual-licensed: AGPLv3, or the JUCE 8 licence (a free "Starter" tier below a revenue limit, paid above). Building
and using it yourself is fine either way; pick one before distributing the app.
