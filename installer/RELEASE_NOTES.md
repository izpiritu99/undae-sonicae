Undae Sonicae, native edition: a pattern-based DAW with a step-sequencer rack, piano roll, song arranger and mixer, its
own synth and sampler, seven experimental instruments, about 60 built-in effects, and plug-ins on the desktop.
Projects (`.undae.json`) open on every platform.

## Since 0.5.3 (for the next release)

- **Arpeggiator starts at once**: with the transport stopped, a held arpeggio key could stay silent for seconds, or until
  something else played, because the engine had gone to rest. It now keeps playing, and the first step sounds as you press
  the key instead of waiting for the next beat. Changing the rate while holding keeps it going. With the transport playing,
  steps still follow the song's beat.

## What's new in 0.5.3

- **Automation clips**: automation now comes in clips that sit on the song's tracks like patterns, so you can put each
  one under the music it shapes. Drag a clip by its name strip to move it to any track or time, and drag its right edge to
  resize it. Cut, copy, paste, duplicate, mute or delete it with the same tools, keys and menus as pattern clips. Click
  inside a clip to add a point, and right-click a point to remove it. Each automated control is listed in the Picker:
  click it, then click a track to place another clip, or drag it onto a track. Older projects open with each lane as one
  clip on a track of its own.
- **Help box**: the box beside Undo shows the name and description of whatever the mouse is over, so you can tell what
  each icon does (for example the Slice tool in the Piano Roll and Song view). You can turn it off in Settings.
- **Stuck notes**: a note played on the computer keys now stops when you let go, even if a menu (such as Wave) was
  open at the time.
- **Smoother playback while editing**: old copies of the project are now freed outside the audio thread. Before, a knob
  or clip drag could cause small dropouts.
- **Experimental instruments** (Rack › + Channel › Experimental instruments): Attractor (chaos oscillators), Resonator
  (bowed, blown and struck physical models), Partials (additive resynthesis of any sound), Image synth (play pictures;
  draw on them or drop one in), Goo drums (drums blended by a stirred fluid), Handheld chip and FM chip (two classic
  console sound chips, emulated as the chips compute).
- **Grow** (synth page): eight mutated branches of the patch to try, or breed patches towards a sound you choose.
- **Ten experimental effects**: tape mangler, twin shifter, grain plotter, drone mesh, band destroyer, spectral shaper,
  pitch delay trio, spectral bands, shifter echo and band grains, under Experimental & glitch in + Add effect.
- **Volume controls follow loudness**: channel volume, mixer faders, sends and instrument Level now change evenly in dB
  across their travel and show dB, so -15 dB sits near the middle instead of in the last fifth. Saved levels are
  unchanged.
- **Even levels**: every experimental instrument now plays at about the regular synth's level, so chords no longer clip
  or push the master limiter. The band destroyer matches each band's level before and after its distortion, so its
  shapes and Drive change the character, not the loudness.
- **Hear knob moves on held notes**: hold a note and turn a knob on the synth, sampler or any experimental instrument,
  and the note changes as you turn. Pitch, levels, waves, filters, drive, envelopes, LFOs, modulation and every
  experimental instrument's settings all work this way (effects already did). Switching oscillators on, or changing the
  unison count, still takes effect from the next note.
- **No more missing notes**: Partials is about six times lighter and Image synth twice as light, so chords no longer
  overload the audio. An Image synth note played while a picture was being stored now sounds instead of staying silent.

## What's new in 0.5.2

- **Plug-in folders**: Settings › Plug-ins › Add plug-in folder… as many times as you like, on any drive; each is
  searched (with its sub-folders) on every scan, and ✕ forgets one.
- **Mixer in a short deck**: the fader gets shorter and the waveform steps aside first; if it still does not fit, every
  strip shows → Master and + send right under its name, so they never fall off the bottom.
- **Input meters without monitoring**: a bus with an input shows its level and waveform even with Monitor off; you
  just do not hear it.
- **Recording delay**: recorded audio and notes are moved earlier by the device's delay, so they land where you played;
  Settings › Audio › Recording delay has an extra offset for devices that report it wrong.

## What's new in 0.5.1

- **Graphical EQ**: the Parametric EQ and EQ show their curve over the live spectrum; drag the numbered bands, use the
  mouse wheel for width, right-click a band for its options.
- **Modulation** now lives in the Instrument view (Instrument | Modulation tabs) instead of its own tab.
- **Sound lists**: right-click a sound to hear it before choosing it (Sound Design, sampler, Rack, Audio Lab);
  "Your own audio file…" is first in Sound Design. Right-click never repeats a left-click any more.

## What's new in 0.5.0

- **Back panel**: Mixer › Back turns the strips round; drag cables from OUT to IN for sends, to SIDE for side-chain keys.
- **More modulation**: MIDI controllers, note velocity and a 16-step sequencer as sources; plug-in parameters as
  targets; a ring shows which knobs a modulator moves.
- **Mastering page**: put songs in order, one mastering chain for all, match loudness (LUFS), set a ceiling, export the
  album as WAV or FLAC with titles.
- **Arrangements as scenes**: each arrangement can keep its own mixer, and switch while playing (Alt+PageUp / PageDown).
- **Video for scoring** (Windows, macOS): Project › Video opens a window that follows the song.
- **Your actions and scripts** (Ctrl+Shift+A): chain commands into one, or write a short JavaScript, and give it a key.
- **Source / destination editing** (Song › Edit): place part of a take at the play marker, or fit it into a time
  selection.
- **MIDI transformer** on every instrument: split a keyboard by key range, transpose, reshape velocity.
- **Cross-fader**: put buses on side A or B (right-click a bus) and fade between them; it can be automated, modulated or
  linked to a controller.

## What's new in 0.4.0

- **Universal modulation**: LFOs (sine, triangle, saw, square, random; free or synced to the song) and envelope
  followers that move any level, pan or effect setting, each by its own depth. Right-click any knob or fader ›
  Modulate with…, or open the new Modulation view. An envelope follower on the drums moving another bus's level makes an
  instant side-chain duck.
- **Analog emulations**: Tape machine, Opto compressor, Bus (VCA) compressor, FET compressor, Spring reverb, Plate
  reverb and Passive EQ (Mixer › Add effect › Analog emulation).
- **Link mode**: the chain button on the top bar. Click any knob, fader or pan, move a knob on your MIDI controller,
  repeat. Linked controls show their CC number.
- **Send cables**: the Mixer draws a patch lead from each send to the bus it feeds, with light running along it while
  the sound plays.
- **Recording**: the metronome no longer ends up in microphone takes (by default it plays the count-in, then goes quiet
  while recording; or send it to outputs 3-4 for headphones; Settings › Audio › Metronome). "Blend recorded notes" in the
  Record dialog (off: a new take replaces the channel's old notes).
- **Workflow**: Alt+A makes an automation lane for the last control you moved, Alt+L links it to a MIDI knob;
  wheel-click drag (with or without Shift) moves around the Song view too; a beat pulse on the position display, view
  fades, and a flash on newly added effects.
- Hearing yourself while recording: in the Mixer pick the bus's input (IN) and turn on Mon (use headphones).

## Downloads

| Platform | File | Notes |
| --- | --- | --- |
| Windows 10 / 11 (64-bit) | `Undae-Sonicae-*-windows-setup.exe` | Installer: Start menu entry, uninstaller, VST2 / VST3 plug-ins (64- and 32-bit), MP3 export. Windows may show "Windows protected your PC" (the installer is not code-signed): click **More info › Run anyway**. |
| Windows, no install | `Undae-Sonicae-*-windows-portable.zip` | Unzip anywhere and run `Undae Sonicae.exe`. |
| macOS 11+ (Intel and Apple Silicon) | `Undae-Sonicae-*-mac.dmg` | Open it and drag Undae Sonicae to Applications. The first time, macOS blocks it (not notarised): open **System Settings › Privacy & Security** and click **Open Anyway**. Audio Units, VST3 and VST2. |
| Linux (x86-64) | `Undae-Sonicae-*-linux-x86_64.AppImage` | `chmod +x` it and run it. |
| Ubuntu / Debian | `undae-sonicae_*_amd64.deb` | `sudo apt install ./undae-sonicae_*_amd64.deb`; start "Undae Sonicae (native)" from the menu. CLAP and VST3 plug-ins; Windows VSTs through Wine. |
| Android 8+ (arm64) | `Undae-Sonicae-*-android.apk` | Allow installing from this source when asked. If an older copy signed by another computer is installed, remove it first. Plug-ins come from a computer over Wi-Fi (Settings › Plug-in server). |

Plug-in folders: Windows uses the standard VST folders (add more with the `UNDAE_VST_PATH` environment variable,
separated by `;`); macOS uses `/Library/Audio/Plug-Ins` and `~/Library/Audio/Plug-Ins`.
