Undae Sonicae, native edition: a pattern-based DAW with a step-sequencer rack, piano roll, song arranger and mixer, its
own synth and sampler, 50 built-in effects, and plug-ins on the desktop. Projects (`.undae.json`) open on every platform.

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
