// The project as the engine sees it, read from the same JSON the JavaScript version saves (.undae.json files, or a bare
// project object). Field names and defaults follow app/js/state.js.
#pragma once
#include <algorithm>
#include <cmath>
#include <map>
#include <optional>
#include <string>
#include <vector>
#include <juce_core/juce_core.h>

namespace us {

constexpr int PPQ = 96, STEP = 24;

struct Note { std::string id; double t = 0, d = STEP, v = 0.8; int n = 60; double pan = 0, fine = 0, rel = 0, cut = 0, res = 0; bool mute = false, slide = false, hasCut = false, hasRes = false; };
struct Loop { bool on = false; double a = 0, b = 0; };
struct Pattern { std::string id, name, color; double bars = 1; std::map<std::string, std::vector<Note>> notes; Loop loop; };

struct EnvP { double a = 0.005, d = 0.25, s = 0.7, r = 0.2; };
struct OscP { bool on = true; std::string wave = "sawtooth", wave2 = "square"; double oct = 0, semi = 0, fine = 0, level = 0.8, morph = 0, pan = 0; };
struct FilterP { bool on = true; std::string type = "lowpass"; double cutoff = 6000, q = 1, env = 0, key = 0, drive = 0; };
struct LfoP { std::string wave = "sine"; double rate = 5, sync = 0, fade = 0; };
struct ModP { std::string src = "none", dst = "none"; double amt = 0; };
// Physical model voice source, beside the oscillators: "pluck" (Karplus-Strong string: a noise burst circulating in a
// tuned delay with a damping filter) or "mallet" (struck modal resonators of a bar, glass, wood or bell).
struct ModelP { std::string type = "off", mat = "bar"; double decay = 2, bright = 0.6, pos = 0.2, hard = 0.5, level = 0.8; };
struct SynthP {
    OscP osc[3];
    int uni = 1; double detune = 14, spread = 0.5, drift = 0, sub = 0; std::string subWave = "sine"; double subOct = -1, noise = 0, noiseTone = 1, fm = 0, ring = 0;
    FilterP f1, f2; std::string froute = "serial"; std::string shaperType = "off"; double shaperAmt = 0.3;
    EnvP aenv, fenv{ 0.005, 0.3, 0.2, 0.3 }, menv{ 0.01, 0.4, 0, 0.3 }, menv2{ 0.3, 1, 0.5, 0.5 };
    LfoP lfo[3]; std::vector<ModP> mod; double macro[4] = { 0, 0, 0, 0 };
    ModelP pm;
    std::string mode = "poly"; double glide = 0; int voices = 8; double vel = 0.6, gain = 0.7, bendRange = 2;
};

// Granular playback of a sample channel: grains of `size` s, `density` per second, taken around `pos` (0..1 of the
// sample) which moves at `scan` (sample lengths per second), scattered by `jitter` (fraction of the sample), each
// re-pitched by up to `spray` semitones and reversed with probability `rev`, spread across the stereo field.
// A multi-sample zone: notes lo..hi at velocities vlo..vhi (0-127) play `sample`, re-pitched from `root`, `gain` dB.
// Zones covering the same notes and velocities take turns (round robin).
struct Zone { std::string sample; int lo = 0, hi = 127, root = 60, vlo = 0, vhi = 127; double gain = 0; };
// Arpeggiator with a step pattern, for any channel: the notes held on the channel are played one at a time on a grid of
// `rate` notes (locked to the song), in `mode` order over `oct` octaves; step k of the `len`-step pattern sounds only if
// bit k of `steps` is set; each sounds for `gate` of a step.
struct ArpP { bool on = false; std::string mode = "up", rate = "1/16"; int oct = 1; double gate = 0.6; int steps = 0xFFFF, len = 16; };
// MIDI transformer (the routing environment): applied to notes played live on the channel, before they sound or are
// recorded. Notes outside lo..hi are dropped; then transpose; velocity: fixed (when > 0) or curved (curve -1..1: soft..hard) and scaled.
struct MidiXf { bool on = false; int transpose = 0, lo = 0, hi = 127; double velScale = 1, velCurve = 0, velFixed = 0; };
inline bool transformNote(const MidiXf& x, int& note, double& vel) {
    if (!x.on) return true; if (note < x.lo || note > x.hi) return false;
    note = std::clamp(note + x.transpose, 0, 127);
    if (vel > 0) { double v = x.velFixed > 0 ? x.velFixed : std::pow(std::clamp(vel, 0.0, 1.0), std::pow(4.0, x.velCurve)) * x.velScale; vel = std::clamp(v, 0.01, 1.0); }
    return true;
}
// cross-fader: a bus on side A (1) or B (2) is faded by the position x (0 = all A, 1 = all B); both are at full in the middle
inline double xfadeGain(int side, double x) { if (side == 1) x = 1 - x; else if (side != 2) return 1; return std::min(1.0, std::sqrt(2.0) * std::sin(x * 1.5707963267948966)); }
struct GranP { bool on = false; double pos = 0.3, scan = 0, size = 0.08, density = 24, jitter = 0.03, spray = 0, spread = 0.6, rev = 0; };

struct FxSlot { std::string id, type; bool on = true; juce::NamedValueSet p; double num(const char* k, double def) const; std::string str(const char* k, const std::string& def) const; };

struct Channel {
    std::string id, name, type = "sample", color = "#5aa9ff";   // type: sample | synth | plugin | engine
    double vol = 0.8, pan = 0; bool mute = false, solo = false;
    std::string bus = "master"; int root = 60; std::string sample = "inst:keys";
    double tune = 0, fine = 0, start = 0, att = 0, rel = 0.08; bool gate = false, rev = false, cut = false; int choke = 0;
    ArpP arp; MidiXf xf;
    bool slice = false; std::vector<double> slices;   // beat slicer: start times (s) of the slices; key root + k plays slice k
    GranP gran; std::vector<Zone> zones;   // zones, when present, replace `sample`
    std::optional<SynthP> synth;
    FxSlot inst;      // type engine: one of the built-in instruments (inst.type: chaos, chip, fm, ...) and its settings
    juce::var plug;   // plug-in slot { path, pid, name, fmt, state, v<id>... }
    std::string group;   // rack group (Alt+G)
};

struct Send { std::string to; double amt = 0; };
struct Bus {
    std::string id, name, kind = "insert";   // master | insert | send
    double vol = 1, pan = 0, width = 1; bool mute = false, solo = false, mono = false, inv = false, toMaster = true;
    std::vector<Send> sends; std::vector<FxSlot> fx;
    std::string input; bool arm = false, mon = false, stereo = false; int xfade = 0;   // live input: device channel ("" none, "default"), record arm, monitor; xfade: cross-fader side (0 none, 1 A, 2 B)
};
struct Clip { std::string id, pat, color; int track = 0; double start = 0, len = 1, off = 0; bool mute = false; std::string group; };
struct AudioClip { std::string id, sample, name, bus = "master", color, group; int track = 0; double start = 0, len = 1, off = 0, gain = 1, bpm = 0; bool stretch = true, mute = false; };
struct AutoPt { double t = 0, v = 0; };
// automation clips: like pattern clips, they sit on the song's tracks (any track, next to the music they shape) and cover
// start..start+len (bars), with points in ticks from their own start; they can be moved, cut, copied, pasted and muted.
// The lane (one per target) only groups the clips of one control. Between clips the lane holds the last clip's end value, before
// the first one it holds the first clip's start value; a lane whose clips are all muted leaves the control alone.
struct AutoClip { std::string id, color; int track = 0; double start = 0, len = 4; bool mute = false; std::vector<AutoPt> pts;
                  double at(double rel) const;   // the value rel ticks after the clip's start (held before the first / after the last point)
                  void sortPts(); };
struct AutoLane { std::string id, target; std::vector<AutoClip> clips;
                  bool valueAt(double tick, double bar, double& v) const;   // false when no unmuted clip
                  static AutoLane make(const std::string& target, double v, double bars);   // one clip from the start, at value v
                  AutoClip* clipAt(double bar);   // the unmuted clip covering this bar position (the topmost), or null
};
struct Marker { std::string id, name; double t = 0; };   // bars
struct Link { std::string id, target; int ch = 0, cc = 0; };   // a MIDI controller linked to an automation target
// Universal modulation: an LFO (sine, triangle, saw, square, random) or an envelope follower (a bus's level) moving any
// number of targets (the same ids automation and MIDI links use), each by its own depth (-1..1, a share of the range).
// lo / hi: the target's range, kept here so the engine needs no UI specs.
struct ModTarget { std::string target; double amt = 0.3, lo = 0, hi = 1; };
// kind: "lfo", "env" (src: a bus), "cc" (src: controller number), "vel" (the last note's velocity), "steps" (a 16-step
// sequence of 0..1 values, one step per `sync` note length)
struct Modulator { std::string id, name, kind = "lfo", shape = "sine", sync = "1/4", src; double rate = 1, phase = 0, rel = 0.2; bool on = true; std::vector<ModTarget> targets;
                   std::vector<double> steps = std::vector<double>(16, 0.5); };

struct Project {
    std::string name = "Untitled";
    double bpm = 120, swing = 0, masterPitch = 0, xfader = 0.5; int keyRoot = 0; std::string keyScale = "chromatic"; int swingDiv = 16, sigN = 4, sigD = 4;
    std::vector<Channel> channels; std::vector<Pattern> patterns; std::vector<Bus> buses;
    int tracks = 6; std::vector<Clip> clips; std::vector<AudioClip> audio; std::vector<AutoLane> autos; std::vector<Marker> markers;
    std::vector<Link> links; std::vector<Modulator> mods; std::string rackGroup;
    std::string video; double videoOffset = 0;   // a video to score to: the file (not embedded) and the song time (s) its start sits at
    struct Arr { std::string id, name; juce::var song, mixer; };   // arrangements: the current one is the song above, the others keep their song (and, with arrMixer, their mixer) as JSON
    std::vector<Arr> arrs; std::string arrCur; bool arrMixer = false;   // arrMixer: each arrangement keeps its own mixer state (chunks / scenes)   // rack filter: "" all, "-" unsorted, or a group name
    // samples carried inside the file (id -> encoded audio file bytes, and their names); shared by every snapshot
    struct Embedded { std::map<std::string, juce::MemoryBlock> data; std::map<std::string, std::string> names; };
    std::shared_ptr<Embedded> embedded = std::make_shared<Embedded>();
    juce::var raw;   // the project object as read: fields the native edition does not use yet are written back from it

    int beat() const { return PPQ * 4 / sigD; }
    int bar() const { return sigN * beat(); }
    int songBars() const;
    int freeTrack(double a, double b) const;   // the first track with no clip between bars a and b (== tracks when all are taken)
    AutoLane& addAutoLane(const std::string& target, double v);   // a lane with one clip over the song on a free track (adds a track if needed)
    const Pattern* pattern(const std::string& id) const;
    const Bus* findBus(const std::string& id) const;
    const Channel* findChannel(const std::string& id) const;
    double secondsPerTick() const { return 60.0 / bpm / PPQ; }
};

// Throws std::runtime_error with a readable message when the file is not a project.
Project loadProject(const juce::File& file);
Project parseProject(const juce::var& root);
// The project as the app's JSON: every field the engine knows, merged into what was read (unknown fields kept, matched by id).
juce::var projectToVar(const Project& p);
void saveProject(const Project& p, const juce::File& file);   // .undae.json with the embedded samples
std::string newId();   // like util.js uid()
juce::var songToVar(const Project& p);                 // the current song (tracks, clips, audio, automation, markers) as JSON
void songFromVar(Project& p, const juce::var& song);   // replace the current song
juce::var mixerToVar(const Project& p);               // the mixer's state (levels, pans, mutes, solos, sends, effect settings) by bus id
void mixerFromVar(Project& p, const juce::var& mix);   // put it back on the buses and effects that still exist

}   // namespace us
