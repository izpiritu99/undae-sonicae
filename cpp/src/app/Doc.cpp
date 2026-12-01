#include "Doc.h"

namespace ui {
static juce::String u8s(const char* s) { return juce::String::fromUTF8(s); }

const std::vector<FxSpec>& fxSpecs() {
    static const std::vector<FxSpec> v = {
        { "eq", "EQ", { { "low", "Low", -18, 18, 0, false, {} }, { "mid", "Mid", -18, 18, 0, false, {} }, { "midf", "Mid Hz", 200, 8000, 1000, true, {} }, { "high", "High", -18, 18, 0, false, {} } } },
        { "filter", "Filter", { { "type", "Type", 0, 0, 0, false, { "lowpass", "highpass", "bandpass", "notch" } }, { "cut", "Cutoff", 30, 18000, 2000, true, {} }, { "q", "Reso", 0.1, 20, 1, true, {} } } },
        { "comp", "Compressor", { { "thr", "Thresh", -60, 0, -18, false, {} }, { "ratio", "Ratio", 1, 20, 4, false, {} }, { "att", "Attack", 0.001, 0.3, 0.01, true, {} }, { "rel", "Release", 0.02, 1, 0.15, true, {} }, { "knee", "Knee", 0, 40, 12, false, {} }, { "gain", "Makeup", 0, 24, 0, false, {} } } },
        { "limiter", "Limiter", { { "in", "Input", -12, 24, 0, false, {} }, { "ceil", "Ceiling", -24, 0, -1, false, {} }, { "rel", "Release", 0.01, 0.6, 0.08, true, {} } } },
        { "reverb", "Reverb", { { "size", "Size", 0.2, 8, 2.2, true, {} }, { "damp", "Damp", 0, 1, 0.5, false, {} }, { "pre", "Pre-delay", 0, 200, 10, false, {} }, { "mix", "Mix", 0, 1, 0.3, false, {} } } },
        { "delay", "Delay", { { "time", "Time", 20, 1500, 375, true, {} }, { "fb", "Feedback", 0, 0.95, 0.4, false, {} }, { "tone", "Tone", 300, 16000, 5000, true, {} }, { "mix", "Mix", 0, 1, 0.3, false, {} } } },
        { "chorus", "Chorus", { { "rate", "Rate", 0.05, 8, 0.8, true, {} }, { "depth", "Depth", 0, 1, 0.5, false, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "phaser", "Phaser", { { "rate", "Rate", 0.05, 8, 0.4, true, {} }, { "depth", "Depth", 0, 1, 0.7, false, {} }, { "fb", "Feedback", 0, 0.9, 0.4, false, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "dist", "Distortion", { { "drive", "Drive", 0, 1, 0.4, false, {} }, { "tone", "Tone", 400, 18000, 8000, true, {} }, { "level", "Level", 0, 1.5, 0.7, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "crush", "Bitcrush", { { "bits", "Bits", 2, 16, 8, false, {} }, { "tone", "Tone", 400, 18000, 12000, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "duck", "Peak controller", { { "src", "Triggered by", 0, 0, 0, false, { "@buses" } }, { "mode", "Duck", 0, 0, 0, false, { "full", "band" } }, { "depth", "Depth", 0, 36, 12, false, {} }, { "sens", "Sensitivity", 0.5, 12, 3, false, {} },
            { "decay", "Decay", 0.02, 1, 0.15, true, {} }, { "freq", "Band Hz", 30, 12000, 120, true, {} }, { "q", "Band width", 0.3, 8, 1, true, {} } } },
        { "peq", "Parametric EQ", { { "hps", "Low cut", 0, 0, 0, false, { "off", "12 dB/oct", "24 dB/oct" } }, { "hpf", "Cut Hz", 20, 2000, 80, true, {} },
            { "lsf", "Low Hz", 30, 1000, 120, true, {} }, { "lsg", "Low", -18, 18, 0, false, {} },
            { "p1f", "Band 1 Hz", 40, 1200, 250, true, {} }, { "p1g", "Band 1", -18, 18, 0, false, {} }, { "p1q", "Width 1", 0.2, 10, 1, true, {} },
            { "p2f", "Band 2 Hz", 200, 6000, 1200, true, {} }, { "p2g", "Band 2", -18, 18, 0, false, {} }, { "p2q", "Width 2", 0.2, 10, 1, true, {} },
            { "p3f", "Band 3 Hz", 1000, 18000, 5000, true, {} }, { "p3g", "Band 3", -18, 18, 0, false, {} }, { "p3q", "Width 3", 0.2, 10, 1, true, {} },
            { "hsf", "High Hz", 1000, 18000, 8000, true, {} }, { "hsg", "High", -18, 18, 0, false, {} },
            { "lps", "High cut", 0, 0, 0, false, { "off", "12 dB/oct", "24 dB/oct" } }, { "lpf", "Cut Hz", 1000, 20000, 18000, true, {} }, { "out", "Output", -18, 18, 0, false, {} } } },
        { "deess", "De-esser", { { "mode", "Turn down", 0, 0, 0, false, { "split", "wide" } }, { "listen", "Listen", 0, 0, 0, false, { "off", "on" } },
            { "freq", "From Hz", 2000, 12000, 6000, true, {} }, { "thr", "Thresh", -60, 0, -30, false, {} }, { "range", "Range", 0, 24, 10, false, {} } } },
        { "sat", "Saturator", { { "mode", "Character", 0, 0, 0, false, { "tube", "tape", "transformer", "clip", "exciter" } }, { "drive", "Drive", 0, 30, 6, false, {} },
            { "bias", "Bias", 0, 1, 0.2, false, {} }, { "band", "Excite Hz", 1000, 12000, 3000, true, {} }, { "tone", "Tone", 1000, 20000, 14000, true, {} },
            { "mix", "Mix", 0, 1, 1, false, {} }, { "out", "Output", -18, 6, 0, false, {} } } },
        // analog emulations (original designs; option lists start with the default)
        { "tape", "Tape machine", { { "speed", "Speed", 0, 0, 0, false, { "15 ips", "7.5 ips", "30 ips" } }, { "drive", "Drive", 0, 24, 6, false, {} }, { "bias", "Bias", 0, 1, 0.3, false, {} },
            { "bump", "Head bump", 0, 6, 2, false, {} }, { "wow", "Wow", 0, 1, 0.15, false, {} }, { "flutter", "Flutter", 0, 1, 0.1, false, {} }, { "hiss", "Hiss", 0, 1, 0.05, false, {} },
            { "mix", "Mix", 0, 1, 1, false, {} }, { "out", "Output", -18, 6, 0, false, {} } } },
        { "opto", "Opto compressor", { { "red", "Peak reduction", 0, 100, 40, false, {} }, { "gain", "Gain", 0, 30, 6, false, {} }, { "mode", "Mode", 0, 0, 0, false, { "compress", "limit" } },
            { "emph", "HF emphasis", 0, 1, 0.3, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "vca", "Bus compressor", { { "thr", "Thresh", -40, 0, -16, false, {} }, { "ratio", "Ratio", 0, 0, 0, false, { "4", "2", "10" } },
            { "att", "Attack", 0, 0, 0, false, { "10 ms", "0.1 ms", "0.3 ms", "1 ms", "3 ms", "30 ms" } }, { "rel", "Release", 0, 0, 0, false, { "auto", "0.1 s", "0.3 s", "0.6 s", "1.2 s" } },
            { "hpf", "Side HPF", 0, 0, 0, false, { "off", "60 Hz", "90 Hz", "150 Hz" } }, { "gain", "Makeup", 0, 24, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "fet", "FET compressor", { { "in", "Input", 0, 48, 20, false, {} }, { "out", "Output", -30, 12, -6, false, {} }, { "att", "Attack ms", 0.02, 0.8, 0.1, true, {} },
            { "rel", "Release ms", 50, 1100, 250, true, {} }, { "ratio", "Ratio", 0, 0, 0, false, { "4", "8", "12", "20", "all" } }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "spring", "Spring reverb", { { "decay", "Decay", 0.5, 6, 2.5, true, {} }, { "tone", "Tone Hz", 1500, 8000, 4500, true, {} }, { "drip", "Drip", 0, 1, 0.5, false, {} },
            { "springs", "Springs", 0, 0, 0, false, { "3", "2" } }, { "width", "Width", 0, 1, 0.8, false, {} }, { "mix", "Mix", 0, 1, 0.3, false, {} } } },
        { "plate", "Plate reverb", { { "decay", "Decay", 0.1, 0.98, 0.6, false, {} }, { "damp", "Damp Hz", 1000, 18000, 7000, true, {} }, { "bw", "Input Hz", 1000, 20000, 12000, true, {} },
            { "size", "Size", 0.6, 1.4, 1, false, {} }, { "pre", "Pre-delay", 0, 100, 10, false, {} }, { "mod", "Motion", 0, 1, 0.4, false, {} }, { "mix", "Mix", 0, 1, 0.25, false, {} } } },
        { "passeq", "Passive EQ", { { "lf", "Low Hz", 0, 0, 0, false, { "60", "20", "30", "100" } }, { "lboost", "Low boost", 0, 10, 0, false, {} }, { "latten", "Low atten", 0, 10, 0, false, {} },
            { "hf", "High Hz", 0, 0, 0, false, { "8k", "3k", "4k", "5k", "10k", "12k", "16k" } }, { "hboost", "High boost", 0, 10, 0, false, {} }, { "bw", "Bandwidth", 0, 1, 0.5, false, {} },
            { "af", "Atten Hz", 0, 0, 0, false, { "10k", "5k", "20k" } }, { "hatten", "High atten", 0, 10, 0, false, {} }, { "color", "Colour", 0, 1, 0.3, false, {} }, { "out", "Output", -18, 6, 0, false, {} } } },
        { "fdn", "Vault reverb", { { "mode", "Space", 0, 0, 0, false, { "hall", "room", "plate", "gated" } }, { "decay", "Decay", 0.2, 20, 2.5, true, {} },
            { "size", "Size", 0.3, 2, 1, false, {} }, { "damp", "Damp Hz", 1000, 20000, 6000, true, {} }, { "pre", "Pre-delay", 0, 200, 15, false, {} },
            { "mod", "Motion", 0, 1, 0.3, false, {} }, { "width", "Width", 0, 1, 1, false, {} }, { "mix", "Mix", 0, 1, 0.25, false, {} } } },
        { "gate", "Gate", { { "src", "Key from", 0, 0, 0, false, { "@buses" } }, { "thr", "Open at", -80, 0, -40, false, {} }, { "hyst", "Close below", 0, 20, 4, false, {} },
            { "att", "Attack", 0.0001, 0.05, 0.001, true, {} }, { "hold", "Hold", 0, 0.5, 0.05, false, {} }, { "rel", "Release", 0.01, 2, 0.15, true, {} },
            { "range", "Range", 0, 80, 80, false, {} }, { "hpf", "Detect from Hz", 20, 2000, 20, true, {} } } },
        { "trans", "Transients", { { "attack", "Attack", -100, 100, 0, false, {} }, { "sustain", "Sustain", -100, 100, 0, false, {} }, { "out", "Output", -18, 18, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "imager", "Stereo width", { { "width", "Width %", 0, 200, 100, false, {} }, { "bass", "Bass", 0, 0, 0, false, { "off", "mono" } }, { "mono", "Mono below Hz", 40, 500, 120, true, {} },
            { "haas", "Widen ms", 0, 30, 0, false, {} }, { "bal", "Balance", -1, 1, 0, false, {} } } },
        { "echo", "Tempo delay", { { "sync", "Time", 0, 0, 0, false, { "1/8", "1/16", "1/8 triplet", "1/8 dotted", "1/4 triplet", "1/4", "1/4 dotted", "1/2", "1 bar", "free" } },
            { "mode", "Echoes", 0, 0, 0, false, { "stereo", "ping-pong" } }, { "time", "Free ms", 20, 2000, 375, true, {} }, { "spread", "Right later", 0, 0.5, 0, false, {} },
            { "fb", "Feedback", 0, 0.98, 0.45, false, {} }, { "lo", "Low cut", 20, 2000, 120, true, {} }, { "hi", "High cut", 1000, 20000, 6000, true, {} },
            { "drive", "Drive", 0, 1, 0, false, {} }, { "wow", "Wow", 0, 1, 0, false, {} }, { "duck", "Duck", 0, 1, 0, false, {} }, { "mix", "Mix", 0, 1, 0.3, false, {} } } },
        { "glitch", "Glitch", { { "grid", "Every", 0, 0, 0, false, { "1/8", "1/16", "1/4", "1/2" } }, { "slice", "Repeat size", 0, 0, 0, false, { "1/32", "1/16", "1/8", "1/64" } },
            { "repeat", "Repeat", 0, 1, 0.3, false, {} }, { "reverse", "Reverse", 0, 1, 0.15, false, {} }, { "stop", "Tape stop", 0, 1, 0.1, false, {} }, { "gate", "Chop", 0, 1, 0.1, false, {} },
            { "seed", "Pattern", 1, 64, 1, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "vocoder", "Vocoder", { { "src", "Carrier", 0, 0, 0, false, { "@buses" } }, { "pitch", "Buzz note", 24, 72, 48, false, {} }, { "bands", "Bands", 4, 32, 20, false, {} },
            { "lo", "Low Hz", 60, 400, 100, true, {} }, { "hi", "High Hz", 2000, 12000, 8000, true, {} }, { "q", "Band width", 0.5, 2, 1, false, {} }, { "shift", "Formant", -1, 1, 0, false, {} },
            { "att", "Attack", 0.001, 0.05, 0.004, true, {} }, { "rel", "Release", 0.01, 0.4, 0.04, true, {} }, { "noise", "Hiss", 0, 1, 0.3, false, {} },
            { "out", "Output", -12, 24, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "meters", "Meters", { { "view", "Show", 0, 0, 0, false, { "spectrum", "scope", "tuner" } } } },
        { "pitchfix", "Pitch correct", { { "key", "Key", 0, 0, 0, false, { "song", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } },
            { "scale", "Scale", 0, 0, 0, false, { "song", "chromatic", "major", "minor", "major pentatonic", "minor pentatonic", "blues", "harmonic minor", "dorian", "mixolydian" } },
            { "speed", "Speed ms", 0, 400, 20, false, {} }, { "amount", "Amount", 0, 1, 1, false, {} }, { "formant", "Formant", -6, 6, 0, false, {} },
            { "low", "Lowest Hz", 60, 300, 90, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "multiband", "Multiband comp", { { "listen", "Listen", 0, 0, 0, false, { "all", "low", "mid", "high" } }, { "x1", "Low / mid Hz", 40, 1000, 200, true, {} }, { "x2", "Mid / high Hz", 1000, 10000, 3000, true, {} },
            { "lthr", "Low thresh", -60, 0, -20, false, {} }, { "lratio", "Low ratio", 1, 20, 3, false, {} }, { "lgain", "Low gain", -12, 12, 0, false, {} },
            { "mthr", "Mid thresh", -60, 0, -20, false, {} }, { "mratio", "Mid ratio", 1, 20, 3, false, {} }, { "mgain", "Mid gain", -12, 12, 0, false, {} },
            { "hthr", "High thresh", -60, 0, -20, false, {} }, { "hratio", "High ratio", 1, 20, 3, false, {} }, { "hgain", "High gain", -12, 12, 0, false, {} },
            { "att", "Attack", 0.001, 0.1, 0.01, true, {} }, { "rel", "Release", 0.02, 1, 0.15, true, {} }, { "out", "Output", -12, 12, 0, false, {} } } },
        { "flanger", "Flanger", { { "sync", "Sweep", 0, 0, 0, false, { "free", "1/4", "1/2", "1 bar" } }, { "rate", "Free Hz", 0.02, 5, 0.25, true, {} }, { "delay", "Delay ms", 0.3, 10, 2, true, {} },
            { "depth", "Depth", 0, 1, 0.7, false, {} }, { "fb", "Feedback", -0.95, 0.95, 0.5, false, {} }, { "phase", "Stereo deg", 0, 180, 90, false, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "ringmod", "Ring mod", { { "wave", "Wave", 0, 0, 0, false, { "sine", "triangle", "square" } }, { "freq", "Freq Hz", 1, 5000, 440, true, {} }, { "lfo", "Wobble", 0, 1, 0, false, {} },
            { "lrate", "Wobble Hz", 0.05, 10, 1, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "fshift", "Freq shifter", { { "stereo", "Right side", 0, 0, 0, false, { "same", "opposite" } }, { "shift", "Shift Hz", -1000, 1000, 100, false, {} }, { "fine", "Fine Hz", -10, 10, 0, false, {} },
            { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "rotary", "Rotary speaker", { { "speed", "Speed", 0, 0, 0, false, { "slow", "fast", "stop" } }, { "drive", "Drive", 0, 1, 0, false, {} }, { "width", "Width", 0, 1, 1, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "autopan", "Auto-pan", { { "mode", "Moves", 0, 0, 0, false, { "tremolo", "pan" } }, { "shape", "Shape", 0, 0, 0, false, { "sine", "triangle", "square" } },
            { "sync", "Rate", 0, 0, 0, false, { "1/8", "1/16", "1/8 triplet", "1/4", "1/2", "1 bar", "free" } }, { "rate", "Free Hz", 0.05, 20, 4, true, {} }, { "depth", "Depth", 0, 1, 0.5, false, {} } } },
        { "lofi", "Lo-fi", { { "dither", "Dither", 0, 0, 0, false, { "off", "on" } }, { "rate", "Sample rate", 1000, 48000, 12000, true, {} }, { "bits", "Bits", 2, 16, 12, false, {} },
            { "wow", "Wow", 0, 1, 0, false, {} }, { "noise", "Noise", 0, 1, 0, false, {} }, { "crackle", "Crackle", 0, 1, 0, false, {} },
            { "lo", "Low cut", 20, 1000, 60, true, {} }, { "hi", "High cut", 1000, 20000, 9000, true, {} }, { "narrow", "Narrow", 0, 1, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "pitchshift", "Pitch shifter", { { "semi", "Semitones", -12, 12, 0, false, {} }, { "cents", "Cents", -100, 100, 0, false, {} }, { "win", "Window ms", 20, 100, 50, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "doubler", "Doubler", { { "cents", "Detune c", 0, 30, 9, false, {} }, { "delay", "Delay ms", 5, 40, 18, false, {} }, { "wander", "Wander", 0, 1, 0.5, false, {} }, { "width", "Width", 0, 1, 1, false, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "autofilter", "Auto-filter", { { "type", "Type", 0, 0, 0, false, { "lowpass", "bandpass", "highpass" } }, { "sync", "LFO", 0, 0, 0, false, { "free", "1/16", "1/8", "1/4", "1/2", "1 bar" } },
            { "cut", "Cutoff", 40, 8000, 400, true, {} }, { "q", "Reso", 0.5, 20, 4, true, {} }, { "env", "Envelope oct", -4, 4, 2, false, {} }, { "att", "Attack", 0.001, 0.2, 0.005, true, {} },
            { "rel", "Release", 0.02, 1.5, 0.15, true, {} }, { "lfo", "LFO oct", 0, 4, 0, false, {} }, { "rate", "Free Hz", 0.05, 15, 1, true, {} }, { "drive", "Drive", 0, 1, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "amp", "Amp", { { "cab", "Cabinet", 0, 0, 0, false, { "small", "large", "bright", "none" } }, { "drive", "Drive", 0, 1, 0.5, false, {} }, { "bass", "Bass", -12, 12, 0, false, {} },
            { "mid", "Mid", -12, 12, 0, false, {} }, { "treble", "Treble", -12, 12, 0, false, {} }, { "out", "Output", -18, 12, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "subgen", "Sub enhancer", { { "amount", "Sub", 0, 1, 0.5, false, {} }, { "freq", "Below Hz", 60, 250, 120, true, {} }, { "boost", "Low shelf", 0, 12, 0, false, {} } } },
        { "dyneq", "Dynamic EQ", { { "f1", "Band 1 Hz", 40, 2000, 250, true, {} }, { "q1", "Width 1", 0.3, 8, 1.5, true, {} }, { "t1", "Thresh 1", -60, 0, -30, false, {} }, { "r1", "Range 1", -24, 12, 0, false, {} },
            { "f2", "Band 2 Hz", 500, 16000, 4000, true, {} }, { "q2", "Width 2", 0.3, 8, 1.5, true, {} }, { "t2", "Thresh 2", -60, 0, -30, false, {} }, { "r2", "Range 2", -24, 12, -6, false, {} },
            { "att", "Attack", 0.001, 0.1, 0.005, true, {} }, { "rel", "Release", 0.02, 1, 0.12, true, {} } } },
        { "irverb", "IR reverb", { { "ir", "Impulse", 0, 0, 0, false, { "@samples" } }, { "pre", "Pre-delay", 0, 200, 0, false, {} }, { "lo", "Low cut", 20, 1000, 20, true, {} },
            { "hi", "High cut", 1000, 20000, 20000, true, {} }, { "gain", "Wet gain", -24, 12, 0, false, {} }, { "mix", "Mix", 0, 1, 0.3, false, {} } } },
        { "tgate", "Trance gate", { { "rate", "Rate", 0, 0, 0, false, { "1/16", "1/8", "1/32", "1/8 triplet", "1/4" } }, { "steps", "Pattern", 0, 65535, 46811, false, {} }, { "len", "Steps", 1, 16, 16, false, {} },
            { "depth", "Depth", 0, 1, 1, false, {} }, { "att", "Attack", 0.0005, 0.05, 0.003, true, {} }, { "rel", "Release", 0.002, 0.3, 0.03, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "multitap", "Multi-tap delay", { { "t1", "Tap 1", 0, 0, 0, false, { "1/8", "1/16", "1/8 triplet", "1/8 dotted", "1/4", "1/4 dotted", "1/2", "1 bar" } }, { "l1", "Level 1", 0, 1, 0.8, false, {} }, { "p1", "Pan 1", -1, 1, -0.6, false, {} },
            { "t2", "Tap 2", 0, 0, 0, false, { "1/4", "1/16", "1/8", "1/8 triplet", "1/8 dotted", "1/4 dotted", "1/2", "1 bar" } }, { "l2", "Level 2", 0, 1, 0.6, false, {} }, { "p2", "Pan 2", -1, 1, 0.6, false, {} },
            { "t3", "Tap 3", 0, 0, 0, false, { "1/4 dotted", "1/16", "1/8", "1/8 triplet", "1/8 dotted", "1/4", "1/2", "1 bar" } }, { "l3", "Level 3", 0, 1, 0.45, false, {} }, { "p3", "Pan 3", -1, 1, -0.3, false, {} },
            { "t4", "Tap 4", 0, 0, 0, false, { "1/2", "1/16", "1/8", "1/8 triplet", "1/8 dotted", "1/4", "1/4 dotted", "1 bar" } }, { "l4", "Level 4", 0, 1, 0.3, false, {} }, { "p4", "Pan 4", -1, 1, 0.3, false, {} },
            { "fb", "Feedback", 0, 0.9, 0.3, false, {} }, { "tone", "Tone", 500, 18000, 6000, true, {} }, { "mix", "Mix", 0, 1, 0.3, false, {} } } },
        { "utility", "Utility", { { "phase", "Phase", 0, 0, 0, false, { "normal", "flip left", "flip right", "flip both" } }, { "swap", "Swap L/R", 0, 0, 0, false, { "off", "on" } }, { "mono", "Mono", 0, 0, 0, false, { "off", "on" } },
            { "dc", "Remove DC", 0, 0, 0, false, { "off", "on" } }, { "gain", "Gain", -36, 24, 0, false, {} }, { "pan", "Pan", -1, 1, 0, false, {} } } },
        { "testtone", "Test tone", { { "kind", "Signal", 0, 0, 0, false, { "sine", "sweep", "pink", "white" } }, { "mode", "Signal is", 0, 0, 0, false, { "replace", "add" } }, { "freq", "Freq Hz", 20, 20000, 1000, true, {} },
            { "level", "Level dB", -60, 0, -20, false, {} }, { "sweep", "Sweep s", 2, 60, 10, true, {} } } },
        { "specgate", "Spectral gate", { { "thr", "Above floor dB", 0, 24, 6, false, {} }, { "reduce", "Reduce dB", 0, 48, 18, false, {} }, { "smooth", "Smooth", 0, 1, 0.5, false, {} },
            { "learn", "Floor rise", 0.2, 6, 1, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "ensemble", "Ensemble", { { "rate", "Rate", 0.05, 4, 0.6, true, {} }, { "depth", "Depth", 0, 1, 0.6, false, {} }, { "spread", "Spread", 0, 1, 1, false, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "scratch", "Scratch", { { "rate", "Swing", 0, 0, 0, false, { "1/8", "1/16", "1/4", "1/2", "1 bar" } }, { "shape", "Hand", 0, 0, 0, false, { "sine", "zigzag" } },
            { "depth", "Depth beats", 0.02, 1, 0.25, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "mangle", "Tape mangler", { { "warble", "Warble", 0, 1, 0.4, false, {} }, { "flutter", "Flutter", 0, 1, 0.3, false, {} }, { "chew", "Chew", 0, 1, 0.3, false, {} }, { "digital", "Digital", 0, 1, 0.2, false, {} },
            { "often", "Often", 0, 1, 0.5, false, {} }, { "drive", "Drive", 0, 1, 0.3, false, {} }, { "tone", "Tone", 1000, 18000, 9000, true, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "twinshift", "Twin shifter", { { "amode", "A shifts", 0, 0, 0, false, { "pitch", "frequency" } }, { "asemi", "A semitones", -24, 24, 0.1, false, {} }, { "ahz", "A Hz", -2000, 2000, 0, false, {} },
            { "adelay", "A delay ms", 0, 500, 12, false, {} }, { "afb", "A feedback", 0, 0.9, 0, false, {} },
            { "bmode", "B shifts", 0, 0, 0, false, { "frequency", "pitch" } }, { "bsemi", "B semitones", -24, 24, 0, false, {} }, { "bhz", "B Hz", -2000, 2000, 7, false, {} },
            { "bdelay", "B delay ms", 0, 500, 24, false, {} }, { "bfb", "B feedback", 0, 0.9, 0, false, {} },
            { "rate", "Wander rate", 0.02, 8, 0.4, true, {} }, { "depth", "Wander", 0, 1, 0.3, false, {} }, { "fm", "FM", 0, 1, 0, false, {} }, { "spread", "Spread", 0, 1, 0.7, false, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "grainpath", "Grain plotter", { { "shape", "Path", 0, 0, 0, false, { "circle", "triangle", "square", "figure 8", "spiral", "zigzag" } }, { "rate", "Path speed", 0.02, 10, 0.25, true, {} },
            { "span", "Reach s", 0.05, 4, 1.5, true, {} }, { "size", "Grain ms", 10, 500, 120, true, {} }, { "density", "Grains/s", 1, 60, 12, true, {} }, { "pitch", "Pitch", -24, 24, 0, false, {} },
            { "jitter", "Jitter", 0, 1, 0.2, false, {} }, { "ydoes", "Up the grid", 0, 0, 0, false, { "ring", "crush", "ring left, crush right" } }, { "ring", "Ring Hz", 20, 4000, 300, true, {} },
            { "spread", "Spread", 0, 1, 0.8, false, {} }, { "freeze", "Freeze", 0, 0, 0, false, { "off", "on" } }, { "mix", "Mix", 0, 1, 0.6, false, {} } } },
        { "dronemesh", "Drone mesh", { { "shift", "Shift Hz", -500, 500, 5, false, {} }, { "fb", "Feedback", 0, 0.97, 0.8, false, {} }, { "cut", "Ladder Hz", 50, 12000, 2000, true, {} }, { "reso", "Ladder reso", 0, 1, 0.4, false, {} },
            { "size", "Space", 0, 1, 0.8, false, {} }, { "damp", "Damp", 0, 1, 0.4, false, {} }, { "verb", "Reverb", 0, 1, 0.5, false, {} },
            { "x", "Mesh X", 0, 1, 0.3, false, {} }, { "y", "Mesh Y", 0, 1, 0.3, false, {} }, { "z", "Mesh Z", 0, 1, 0.3, false, {} }, { "mesh", "Mesh", 0, 1, 1, false, {} }, { "drift", "Drift", 0, 1, 0.3, false, {} },
            { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "banddestroy", "Band destroyer", { { "x1", "Split 1 Hz", 40, 1000, 150, true, {} }, { "x2", "Split 2 Hz", 300, 5000, 1200, true, {} }, { "x3", "Split 3 Hz", 2000, 16000, 6000, true, {} },
            { "a1", "Band 1 first", 0, 0, 0, false, { "soft", "off", "hard", "fold", "crush", "rectify", "sine" } }, { "b1", "Band 1 then", 0, 0, 0, false, { "off", "soft", "hard", "fold", "crush", "rectify", "sine" } }, { "d1", "Drive 1", 0, 1, 0.4, false, {} }, { "l1", "Level 1", -24, 6, 0, false, {} },
            { "a2", "Band 2 first", 0, 0, 0, false, { "off", "soft", "hard", "fold", "crush", "rectify", "sine" } }, { "b2", "Band 2 then", 0, 0, 0, false, { "off", "soft", "hard", "fold", "crush", "rectify", "sine" } }, { "d2", "Drive 2", 0, 1, 0.4, false, {} }, { "l2", "Level 2", -24, 6, 0, false, {} },
            { "a3", "Band 3 first", 0, 0, 0, false, { "fold", "off", "soft", "hard", "crush", "rectify", "sine" } }, { "b3", "Band 3 then", 0, 0, 0, false, { "off", "soft", "hard", "fold", "crush", "rectify", "sine" } }, { "d3", "Drive 3", 0, 1, 0.4, false, {} }, { "l3", "Level 3", -24, 6, 0, false, {} },
            { "a4", "Band 4 first", 0, 0, 0, false, { "crush", "off", "soft", "hard", "fold", "rectify", "sine" } }, { "b4", "Band 4 then", 0, 0, 0, false, { "off", "soft", "hard", "fold", "crush", "rectify", "sine" } }, { "d4", "Drive 4", 0, 1, 0.4, false, {} }, { "l4", "Level 4", -24, 6, 0, false, {} },
            { "out", "Output", -24, 12, 0, false, {} }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "specshape", "Spectral shaper", { { "mode", "Mode", 0, 0, 0, false, { "blur", "sustain", "pitch", "cross" } }, { "amount", "Amount", 0, 1, 0.6, false, {} }, { "semi", "Pitch", -24, 24, 7, false, {} },
            { "src", "Cross with", 0, 0, 0, false, { "@buses" } }, { "mix", "Mix", 0, 1, 1, false, {} } } },
        { "pdelay3", "Pitch delay trio", { { "t1", "Time 1 ms", 20, 2000, 250, true, {} }, { "s1", "Pitch 1", -24, 24, 12, false, {} }, { "p1", "Pan 1", -1, 1, -0.7, false, {} },
            { "t2", "Time 2 ms", 20, 2000, 375, true, {} }, { "s2", "Pitch 2", -24, 24, -12, false, {} }, { "p2", "Pan 2", -1, 1, 0.7, false, {} },
            { "t3", "Time 3 ms", 20, 2000, 500, true, {} }, { "s3", "Pitch 3", -24, 24, 7, false, {} }, { "p3", "Pan 3", -1, 1, 0, false, {} },
            { "fb", "Feedback", 0, 0.95, 0.45, false, {} }, { "tone", "Tone", 500, 18000, 6000, true, {} }, { "mix", "Mix", 0, 1, 0.35, false, {} } } },
        { "specbands", "Spectral bands", { { "time", "Time s", 0.02, 1, 0.3, true, {} }, { "pattern", "Pattern", 0, 0, 0, false, { "rising", "falling", "alternating", "scattered" } }, { "fb", "Feedback", 0, 0.95, 0.5, false, {} },
            { "shift", "Shift", -12, 12, 0, false, {} }, { "tilt", "Tilt dB", -12, 12, 0, false, {} }, { "lo", "Low cut", 20, 2000, 20, true, {} }, { "hi", "High cut", 500, 20000, 20000, true, {} }, { "mix", "Mix", 0, 1, 0.5, false, {} } } },
        { "shiftecho", "Shifter echo", { { "time", "Time ms", 10, 2500, 300, true, {} }, { "sync", "Sync", 0, 0, 0, false, { "off", "1/16", "1/8", "1/8 dotted", "1/8 triplet", "1/4", "1/4 dotted", "1/2" } },
            { "fb", "Feedback", 0, 0.98, 0.6, false, {} }, { "shift", "Shift Hz", -1000, 1000, 50, false, {} }, { "dir", "Direction", 0, 0, 0, false, { "up left, down right", "both up", "both down" } },
            { "tone", "Tone", 500, 18000, 7000, true, {} }, { "low", "Low cut", 20, 1000, 80, true, {} }, { "mix", "Mix", 0, 1, 0.4, false, {} } } },
        { "bandgrains", "Band grains", { { "bands", "Bands", 2, 6, 4, false, {} }, { "lo", "Lowest split", 50, 1000, 150, true, {} }, { "hi", "Highest split", 1000, 16000, 6000, true, {} },
            { "size", "Grain ms", 5, 500, 80, true, {} }, { "density", "Grains/s", 1, 80, 15, true, {} }, { "sync", "Rhythm", 0, 0, 0, false, { "free", "1/32", "1/16", "1/8", "1/4" } },
            { "pitch", "Pitch", -24, 24, 0, false, {} }, { "pspread", "Pitch spread", -24, 24, 0, false, {} }, { "jitter", "Jitter", 0, 1, 0.4, false, {} }, { "reverse", "Reverse", 0, 1, 0.1, false, {} },
            { "reach", "Reach s", 0, 2, 0.5, false, {} }, { "tilt", "Tilt dB", -24, 24, 0, false, {} }, { "spread", "Spread", 0, 1, 0.7, false, {} }, { "mix", "Mix", 0, 1, 0.6, false, {} } } },
    };
    return v;
}
const FxSpec* fxSpec(const std::string& t) { for (auto& s : fxSpecs()) if (t == s.type) return &s; return nullptr; }

// envelope, velocity and level: the end of every built-in instrument's list
static std::vector<FxParam> ampParams(double a = 0.005, double d = 0.4, double s = 0.7, double r = 0.3) {
    return { { "#", "Amplitude", 0, 0, 0, false, {} }, { "a", "Attack", 0.001, 4, a, true, {} }, { "d", "Decay", 0.01, 6, d, true, {} }, { "s", "Sustain", 0, 1, s, false, {} }, { "r", "Release", 0.01, 8, r, true, {} },
             { "vel", "Velocity", 0, 2, 0.6, false, {} }, { "gain", "Level", 0, 1.5, 0.7, false, {} } };
}
static FxSpec withAmp(FxSpec s, std::vector<FxParam> amp = ampParams()) { for (auto& p : amp) s.params.push_back(p); return s; }
const std::vector<FxSpec>& instSpecs() {
    static const std::vector<FxSpec> v = {
        withAmp({ "chaos", "Attractor", { { "#", "Chaos oscillators", 0, 0, 0, false, {} },
            { "sys1", "Oscillator 1", 0, 0, 0, false, { "Rossler spiral", "Lorenz butterfly", "Duffing spring" } }, { "chaos1", "Chaos 1", 0, 1, 0.5, false, {} },
            { "sys2", "Oscillator 2", 0, 0, 0, false, { "Duffing spring", "Rossler spiral", "Lorenz butterfly" } }, { "chaos2", "Chaos 2", 0, 1, 0.3, false, {} }, { "ratio2", "Osc 2 pitch", -24, 24, 7, false, {} },
            { "#", "Interaction", 0, 0, 0, false, {} }, { "mix2", "Osc 2 level", 0, 1, 0.3, false, {} }, { "am", "AM", 0, 1, 0, false, {} }, { "fm", "FM", 0, 1, 0.2, false, {} }, { "evolve", "Evolve", 0, 1, 0.2, false, {} }, { "width", "Width", 0, 1, 0.5, false, {} },
            { "#", "Filter", 0, 0, 0, false, {} }, { "cut", "Cutoff", 60, 18000, 6000, true, {} }, { "res", "Resonance", 0, 1, 0.2, false, {} }, { "fenv", "Envelope", -1, 1, 0.3, false, {} } } }),
        withAmp({ "model", "Resonator", { { "#", "Exciter and resonator", 0, 0, 0, false, {} }, { "model", "Model", 0, 0, 0, false, { "bowed string", "blown pipe", "struck metal" } },
            { "pressure", "Pressure", 0, 1, 0.5, false, {} }, { "position", "Position", 0, 1, 0.12, false, {} }, { "damp", "Damping", 0, 1, 0.4, false, {} }, { "inharm", "Inharmonic", 0, 1, 0.3, false, {} },
            { "noise", "Breath noise", 0, 1, 0.1, false, {} }, { "vib", "Vibrato", 0, 1, 0.1, false, {} },
            { "#", "Body and filter", 0, 0, 0, false, {} }, { "body", "Body", 0, 1, 0.4, false, {} }, { "bsize", "Body size", 0, 1, 0.5, false, {} }, { "cut", "Cutoff", 200, 18000, 8000, true, {} }, { "res", "Resonance", 0, 1, 0.1, false, {} }, { "fenv", "Envelope", -1, 1, 0, false, {} } } },
            ampParams(0.02, 0.5, 0.9, 0.4)),
        { "chip", "Handheld chip", { { "#", "Voice", 0, 0, 0, false, {} }, { "voice", "Voice", 0, 0, 0, false, { "pulse", "wave", "noise" } }, { "duty", "Duty", 0, 0, 0, false, { "50 %", "25 %", "12.5 %", "75 %" } },
            { "wave", "Wave", 0, 0, 0, false, { "triangle", "saw", "square", "sine", "organ", "buzz" } }, { "width", "Noise", 0, 0, 0, false, { "15-bit", "7-bit" } },
            { "#", "Envelope and sweep", 0, 0, 0, false, {} }, { "vol", "Start volume", 0, 15, 15, false, {} }, { "envdir", "Envelope", 0, 0, 0, false, { "down", "up" } }, { "envstep", "Step (n/64 s)", 0, 7, 2, false, {} },
            { "sweep", "Sweep pace", 0, 7, 0, false, {} }, { "sweepdir", "Sweep", 0, 0, 0, false, { "up", "down" } }, { "shift", "Sweep shift", 0, 7, 2, false, {} },
            { "#", "Level", 0, 0, 0, false, {} }, { "vel", "Velocity", 0, 2, 0.3, false, {} }, { "gain", "Level", 0, 1.5, 0.6, false, {} } } },
        { "fm", "FM chip", { { "#", "Algorithm", 0, 0, 0, false, {} }, { "alg", "Algorithm", 0, 7, 4, false, {} }, { "fb", "Feedback", 0, 7, 5, false, {} },
            { "lfo", "LFO speed", 0, 8, 0, false, {} }, { "ams", "Tremolo", 0, 3, 0, false, {} }, { "fms", "Vibrato", 0, 7, 0, false, {} },
            { "ladder", "DAC distortion", 0, 0, 0, false, { "on", "off" } }, { "lowpass", "Model 1 low-pass", 0, 0, 0, false, { "on", "off" } },
            { "#", "Operator 1", 0, 0, 0, false, {} }, { "mul1", "Multiple", 0, 15, 2, false, {} }, { "dt1", "Detune", -3, 3, 0, false, {} }, { "tl1", "Total level", 0, 127, 30, false, {} },
              { "ar1", "Attack rate", 0, 31, 31, false, {} }, { "d1r1", "Decay 1 rate", 0, 31, 8, false, {} }, { "d1l1", "Sustain level", 0, 15, 3, false, {} }, { "d2r1", "Decay 2 rate", 0, 31, 2, false, {} }, { "rr1", "Release rate", 0, 15, 7, false, {} },
            { "#", "Operator 2", 0, 0, 0, false, {} }, { "mul2", "Multiple", 0, 15, 1, false, {} }, { "dt2", "Detune", -3, 3, 0, false, {} }, { "tl2", "Total level", 0, 127, 20, false, {} },
              { "ar2", "Attack rate", 0, 31, 31, false, {} }, { "d1r2", "Decay 1 rate", 0, 31, 8, false, {} }, { "d1l2", "Sustain level", 0, 15, 3, false, {} }, { "d2r2", "Decay 2 rate", 0, 31, 2, false, {} }, { "rr2", "Release rate", 0, 15, 7, false, {} },
            { "#", "Operator 3", 0, 0, 0, false, {} }, { "mul3", "Multiple", 0, 15, 1, false, {} }, { "dt3", "Detune", -3, 3, 0, false, {} }, { "tl3", "Total level", 0, 127, 25, false, {} },
              { "ar3", "Attack rate", 0, 31, 31, false, {} }, { "d1r3", "Decay 1 rate", 0, 31, 8, false, {} }, { "d1l3", "Sustain level", 0, 15, 3, false, {} }, { "d2r3", "Decay 2 rate", 0, 31, 2, false, {} }, { "rr3", "Release rate", 0, 15, 7, false, {} },
            { "#", "Operator 4", 0, 0, 0, false, {} }, { "mul4", "Multiple", 0, 15, 1, false, {} }, { "dt4", "Detune", -3, 3, 0, false, {} }, { "tl4", "Total level", 0, 127, 0, false, {} },
              { "ar4", "Attack rate", 0, 31, 31, false, {} }, { "d1r4", "Decay 1 rate", 0, 31, 8, false, {} }, { "d1l4", "Sustain level", 0, 15, 3, false, {} }, { "d2r4", "Decay 2 rate", 0, 31, 2, false, {} }, { "rr4", "Release rate", 0, 15, 7, false, {} },
            { "#", "Level", 0, 0, 0, false, {} }, { "vel", "Velocity", 0, 2, 0.4, false, {} }, { "gain", "Level", 0, 1.5, 0.7, false, {} } } },
        withAmp({ "partials", "Partials", { { "#", "Source", 0, 0, 0, false, {} }, { "sample", "Analyse", 0, 0, 0, false, { "@samples" } }, { "count", "Partials", 1, 48, 48, false, {} },
            { "speed", "Speed", 0.1, 4, 1, true, {} }, { "sus", "Sustain at", 0, 1, 0.3, false, {} },
            { "#", "Bend the partials", 0, 0, 0, false, {} }, { "stretch", "Stretch", -1, 1, 0, false, {} }, { "shift", "Shift Hz", -500, 500, 0, false, {} }, { "oddeven", "Odd / even", -1, 1, 0, false, {} }, { "tilt", "Tilt dB/oct", -12, 12, 0, false, {} },
            { "#", "Modulation and space", 0, 0, 0, false, {} }, { "fm", "FM", 0, 1, 0, false, {} }, { "fmratio", "FM ratio", 0.5, 8, 2, true, {} }, { "spread", "Spread", 0, 1, 0.7, false, {} }, { "orbit", "Orbit Hz", 0, 4, 0.2, false, {} } } },
            ampParams(0.01, 0.5, 0.8, 0.5)),
        withAmp({ "image", "Image synth", { { "#", "Picture A", 0, 0, 0, false, {} }, { "modeA", "Read as", 0, 0, 0, false, { "wavetable", "spectrum", "raw" } }, { "scanA", "Scan", 0, 1, 0, false, {} }, { "speedA", "Scan speed", 0, 4, 0.2, false, {} }, { "lvlA", "Level", 0, 1, 0.7, false, {} },
            { "#", "Picture B", 0, 0, 0, false, {} }, { "modeB", "Read as", 0, 0, 0, false, { "spectrum", "wavetable", "raw" } }, { "scanB", "Scan", 0, 1, 0, false, {} }, { "speedB", "Scan speed", 0, 4, 0.1, false, {} }, { "lvlB", "Level", 0, 1, 0.4, false, {} }, { "pitchB", "Pitch", -24, 24, 0, false, {} },
            { "#", "Wave C", 0, 0, 0, false, {} }, { "waveC", "Wave", 0, 0, 0, false, { "sine", "saw", "square", "noise" } }, { "pitchC", "Pitch", -24, 24, -12, false, {} }, { "lvlC", "Level", 0, 1, 0.2, false, {} }, { "fm", "FM into A and B", 0, 1, 0, false, {} },
            { "#", "Mangle", 0, 0, 0, false, {} }, { "ring", "A x B ring", 0, 1, 0, false, {} }, { "drive", "Drive", 0, 1, 0.3, false, {} }, { "crush", "Crush", 0, 1, 0, false, {} },
            { "cut", "Cutoff", 100, 18000, 9000, true, {} }, { "res", "Resonance", 0, 1, 0.2, false, {} }, { "fenv", "Envelope", -1, 1, 0.2, false, {} } } }),
        { "goo", "Goo drums", { { "#", "Sounds in the corners", 0, 0, 0, false, {} }, { "s1", "Top left", 0, 0, 0, false, { "@samples" } }, { "s2", "Top right", 0, 0, 0, false, { "@samples" } },
            { "s3", "Bottom left", 0, 0, 0, false, { "@samples" } }, { "s4", "Bottom right", 0, 0, 0, false, { "@samples" } },
            { "#", "The fluid", 0, 0, 0, false, {} }, { "swirl", "Swirl", 0, 1, 0.6, false, {} }, { "visc", "Viscosity", 0, 1, 0.3, false, {} }, { "stirx", "Stir X", 0, 1, 0.5, false, {} }, { "stiry", "Stir Y", 0, 1, 0.5, false, {} },
            { "listenx", "Listen X", 0, 1, 0.25, false, {} }, { "listeny", "Listen Y", 0, 1, 0.25, false, {} }, { "drift", "Drift", 0, 1, 0.2, false, {} }, { "keep", "Keep stirring", 0, 0, 0, false, { "off", "on" } },
            { "#", "Goo", 0, 0, 0, false, {} }, { "wobble", "Wobble", 0, 1, 0.2, false, {} }, { "goo", "Goo filter", 0, 1, 0.5, false, {} }, { "tone", "Tone", 300, 18000, 6000, true, {} },
            { "vel", "Velocity", 0, 2, 0.6, false, {} }, { "gain", "Level", 0, 1.5, 0.9, false, {} } } },
    };
    return v;
}
// the Image synth's starting pictures (128 x 64, one byte per pixel, base64)
std::string defaultImage(int which) {
    juce::MemoryBlock mb(128 * 64); auto* d = (uint8_t*)mb.getData();
    for (int y = 0; y < 64; y++) for (int x = 0; x < 128; x++) { const double u = x / 128.0, v = y / 64.0; double val;
        if (which == 0) val = 0.5 + 0.5 * std::sin(juce::MathConstants<double>::twoPi * u * (1 + v * 7)) * std::cos(juce::MathConstants<double>::twoPi * v * 2);
        else val = ((x / 8 + y / 4) % 3 == 0 ? 0.9 : 0.15) * (0.5 + 0.5 * std::sin(u * 13 + v * 5));
        d[y * 128 + x] = (uint8_t)juce::jlimit(0, 255, (int)std::lround(val * 255)); }
    return juce::Base64::toBase64(mb.getData(), mb.getSize()).toStdString();
}
const FxSpec* instSpec(const std::string& t) { for (auto& s : instSpecs()) if (t == s.type) return &s; return nullptr; }
us::FxSlot newInst(const std::string& type) {
    us::FxSlot f; f.id = us::newId(); f.type = type; f.on = true;
    if (auto* s = instSpec(type)) for (auto& q : s->params) { if (q.k[0] == '#') continue; if (q.opts.empty()) f.p.set(q.k, q.def); else f.p.set(q.k, juce::String(q.opts[0][0] == '@' ? "" : q.opts[0])); }
    if (type == "goo") { const char* def[4] = { "808:kick", "808:snare", "808:clap", "808:hat" }; for (int k = 0; k < 4; k++) f.p.set(juce::Identifier("s" + juce::String(k + 1)), juce::String(def[k])); }
    if (type == "image") { f.p.set("imgA", juce::String(defaultImage(0))); f.p.set("imgB", juce::String(defaultImage(1))); }
    return f;
}

const std::vector<FxChain>& fxChains() {
    using V = juce::var; using S = juce::String;
    static const std::vector<FxChain> v = {
        { "Vocal strip", "Low cut, presence, de-esser, compressor, a touch of tape and plate", {
            { "peq", { { "hps", V(S("12 dB/oct")) }, { "hpf", V(90.0) }, { "p2f", V(3000.0) }, { "p2g", V(2.5) }, { "p2q", V(0.8) }, { "hsf", V(10000.0) }, { "hsg", V(2.0) } } },
            { "deess", { { "thr", V(-32.0) }, { "range", V(8.0) } } },
            { "comp", { { "thr", V(-20.0) }, { "ratio", V(3.0) }, { "att", V(0.008) }, { "rel", V(0.12) }, { "gain", V(4.0) } } },
            { "sat", { { "mode", V(S("tape")) }, { "drive", V(4.0) }, { "mix", V(0.5) } } },
            { "fdn", { { "mode", V(S("plate")) }, { "decay", V(1.6) }, { "mix", V(0.12) } } } } },
        { "Drum bus", "Punch, glue and grit for a drum group", {
            { "trans", { { "attack", V(30.0) }, { "sustain", V(-10.0) } } },
            { "comp", { { "thr", V(-16.0) }, { "ratio", V(4.0) }, { "att", V(0.02) }, { "rel", V(0.1) }, { "gain", V(3.0) } } },
            { "sat", { { "mode", V(S("tape")) }, { "drive", V(5.0) }, { "mix", V(0.5) } } },
            { "peq", { { "lsg", V(2.0) }, { "lsf", V(80.0) }, { "hsg", V(2.0) } } } } },
        { "Bass", "Clean low end, a sub layer and steady level", {
            { "peq", { { "hps", V(S("12 dB/oct")) }, { "hpf", V(32.0) }, { "p1f", V(250.0) }, { "p1g", V(-2.0) } } },
            { "subgen", { { "amount", V(0.3) }, { "freq", V(110.0) } } },
            { "comp", { { "thr", V(-22.0) }, { "ratio", V(4.0) }, { "att", V(0.01) }, { "rel", V(0.15) }, { "gain", V(4.0) } } },
            { "sat", { { "mode", V(S("transformer")) }, { "drive", V(6.0) }, { "mix", V(0.6) } } } } },
        { "Mastering", "Tidy lows, three-band control, mono bass, limiter and meters", {
            { "peq", { { "hps", V(S("24 dB/oct")) }, { "hpf", V(25.0) }, { "hsf", V(12000.0) }, { "hsg", V(1.0) } } },
            { "multiband", { { "lthr", V(-18.0) }, { "lratio", V(2.0) }, { "mthr", V(-18.0) }, { "mratio", V(1.6) }, { "hthr", V(-20.0) }, { "hratio", V(2.0) } } },
            { "imager", { { "bass", V(S("mono")) }, { "mono", V(120.0) }, { "width", V(110.0) } } },
            { "limiter", { { "in", V(3.0) }, { "ceil", V(-1.0) } } },
            { "meters", {} } } },
        { "Lo-fi beat", "Old sampler grit, record crackle and wobble", {
            { "lofi", { { "rate", V(16000.0) }, { "bits", V(12.0) }, { "crackle", V(0.3) }, { "wow", V(0.3) }, { "noise", V(0.2) }, { "hi", V(8000.0) } } },
            { "sat", { { "mode", V(S("tape")) }, { "drive", V(6.0) } } },
            { "comp", { { "thr", V(-18.0) }, { "ratio", V(3.0) } } } } },
        { "Guitar", "Amp and cabinet, slap echo and a small room", {
            { "amp", { { "drive", V(0.6) }, { "cab", V(S("small")) }, { "mid", V(2.0) } } },
            { "echo", { { "sync", V(S("1/8 dotted")) }, { "fb", V(0.3) }, { "mix", V(0.18) } } },
            { "fdn", { { "mode", V(S("room")) }, { "decay", V(0.9) }, { "mix", V(0.15) } } } } },
        { "Radio voice", "Narrow band, clipped and squashed", {
            { "peq", { { "hps", V(S("24 dB/oct")) }, { "hpf", V(500.0) }, { "lps", V(S("24 dB/oct")) }, { "lpf", V(3500.0) }, { "p2f", V(1500.0) }, { "p2g", V(4.0) } } },
            { "sat", { { "mode", V(S("clip")) }, { "drive", V(12.0) } } },
            { "comp", { { "thr", V(-25.0) }, { "ratio", V(8.0) }, { "gain", V(6.0) } } } } },
        { "Wide pad", "Doubled, chorused and set in a big hall", {
            { "doubler", { { "mix", V(0.4) } } },
            { "chorus", { { "rate", V(0.4) }, { "depth", V(0.6) }, { "mix", V(0.35) } } },
            { "fdn", { { "mode", V(S("hall")) }, { "decay", V(4.0) }, { "mix", V(0.35) } } },
            { "imager", { { "width", V(140.0) } } } } },
    };
    return v;
}
std::vector<us::FxSlot> chainSlots(const FxChain& c) {
    std::vector<us::FxSlot> out;
    for (auto& [type, ps] : c.slots) { auto f = newFx(type); for (auto& [k, val] : ps) f.p.set(juce::Identifier(k), val); out.push_back(std::move(f)); }
    return out;
}
const std::vector<std::pair<const char*, std::vector<std::string>>>& fxCategories() {
    static const std::vector<std::pair<const char*, std::vector<std::string>>> v = {
        { "EQ & filter", { "eq", "peq", "passeq", "dyneq", "filter", "autofilter" } },
        { "Dynamics", { "comp", "multiband", "limiter", "opto", "vca", "fet", "gate", "specgate", "deess", "trans", "duck" } },
        { "Distortion & colour", { "sat", "tape", "dist", "amp", "crush", "lofi", "subgen" } },
        { "Space", { "reverb", "fdn", "plate", "spring", "irverb", "delay", "echo", "multitap" } },
        { "Analog emulation", { "tape", "opto", "vca", "fet", "passeq", "plate", "spring" } },
        { "Modulation", { "chorus", "ensemble", "phaser", "flanger", "ringmod", "fshift", "rotary", "autopan" } },
        { "Pitch & voice", { "pitchfix", "pitchshift", "doubler", "vocoder" } },
        { "Stereo & creative", { "imager", "glitch", "tgate", "scratch" } },
        { "Experimental & glitch", { "mangle", "twinshift", "grainpath", "dronemesh", "banddestroy", "specshape", "pdelay3", "specbands", "shiftecho", "bandgrains" } },
        { "Utility & meters", { "utility", "meters", "testtone" } },
    };
    return v;
}

us::FxSlot newFx(const std::string& type) {
    us::FxSlot f; f.id = us::newId(); f.type = type; f.on = true;
    if (auto* s = fxSpec(type)) for (auto& q : s->params) {
        if (q.opts.empty()) f.p.set(q.k, q.def);
        else f.p.set(q.k, juce::String(q.opts[0][0] == '@' ? "" : q.opts[0]));
    }
    return f;
}

us::SynthP defSynth() {   // state.js defSynth()
    us::SynthP s;
    s.osc[0] = { true, "sawtooth", "square", 0, 0, 0, 0.8, 0, 0 };
    s.osc[1] = { false, "square", "sine", 0, 0, 7, 0.5, 0, 0 };
    s.osc[2] = { false, "sine", "triangle", -1, 0, 0, 0.5, 0, 0 };
    s.lfo[0] = { "sine", 5, 0, 0 }; s.lfo[1] = { "triangle", 0.4, 0, 0 }; s.lfo[2] = { "sh", 8, 0, 0 };
    s.mod.assign(8, us::ModP{});
    return s;
}

us::Channel newChannel(const us::Project& p, const std::string& type, const std::string& name, const std::string& sample) {
    us::Channel c; c.id = us::newId(); c.type = type; c.name = name; c.sample = sample;
    static const char* cols[] = { "#ff7a59", "#ffb84d", "#e6d15a", "#7bd88f", "#45d0c4", "#5aa9ff", "#9d8cff", "#f277c6" };
    c.color = cols[p.channels.size() % 8];
    c.bus = p.buses.size() > 1 ? p.buses[1].id : "master";
    if (type == "synth") c.synth = defSynth();
    if (sample == "inst:keys") { c.gate = true; c.rel = 0.3; }
    return c;
}

us::Project blankProject() {
    us::Project p; p.name = "Untitled";
    us::Bus m; m.id = "master"; m.name = "Master"; m.kind = "master"; m.vol = 0.9; m.fx.push_back(newFx("limiter")); p.buses.push_back(m);
    us::Pattern pt; pt.id = us::newId(); pt.name = "Pattern 1"; pt.bars = 1; p.patterns.push_back(pt);
    return p;
}

// --- document ------------------------------------------------------------------------------------------------------
void Doc::load(const juce::File& f) { us::Project np = us::loadProject(f); bank.addFromProject(np); setProject(std::move(np), f); }

void Doc::setProject(us::Project np, const juce::File& f) {
    p = std::move(np); file = f; dirty = false;
    ch = p.channels.empty() ? "" : p.channels[0].id; pat = p.patterns.empty() ? "" : p.patterns[0].id;
    hist.clear(); hi = -1; auto s = std::make_shared<us::Project>(p); push(s);
    eng.setProject(s); eng.setPattern(pat);
    sendChangeMessage();
}

void Doc::push(std::shared_ptr<us::Project> s) {
    if (hi + 1 < (int)hist.size()) hist.erase(hist.begin() + hi + 1, hist.end());
    hist.push_back(std::move(s)); if (hist.size() > 200) hist.erase(hist.begin()); hi = (int)hist.size() - 1;
}

void Doc::commit() {
    dirty = true; uncommitted = false; auto s = std::make_shared<us::Project>(p); push(s); eng.update(s);
    sendChangeMessage();
}
void Doc::live() {
    uncommitted = true; auto s = std::make_shared<us::Project>(p); recent.push_back(s); if (recent.size() > 16) recent.pop_front();
    eng.update(s);
}
void Doc::undo() {
    if (uncommitted && hi >= 0) { uncommitted = false; p = *hist[(size_t)hi]; eng.update(hist[(size_t)hi]); sendChangeMessage(); return; }   // an unfinished edit: back to the last step
    if (!canUndo()) return; hi--; p = *hist[(size_t)hi]; eng.update(hist[(size_t)hi]); dirty = true; if (!chan()) ch = p.channels.empty() ? "" : p.channels[0].id; if (!patt()) pat = p.patterns.empty() ? "" : p.patterns[0].id; sendChangeMessage(); }
void Doc::redo() { if (!canRedo()) return; hi++; p = *hist[(size_t)hi]; eng.update(hist[(size_t)hi]); dirty = true; sendChangeMessage(); }
void Doc::save(const juce::File& f) { us::saveProject(p, f); file = f; dirty = false; sendChangeMessage(); }

std::string Doc::addSampleData(const std::string& name, const juce::MemoryBlock& bytes) {
    const std::string id = "imp:" + us::newId();
    if (!bank.add(id, name, bytes)) return {};
    p.embedded->data[id] = bytes; p.embedded->names[id] = name;
    return id;
}
std::string Doc::importAudio(const juce::File& f) {
    juce::MemoryBlock mb; if (!f.loadFileAsData(mb)) return {};
    return addSampleData(f.getFileNameWithoutExtension().toStdString(), mb);
}
void Doc::addSampleChannel(const std::string& id) {
    auto s = bank.get(id); if (!s) return;
    auto c = newChannel(p, "sample", s->name.substr(0, 18), id);
    c.gate = s->id.rfind("inst:", 0) == 0 || s->seconds() > 1.5;   // long sounds play while the note is held
    p.channels.push_back(c); ch = c.id; commit();
}
void Doc::placeAudio(const std::string& id, double startBar, int track) {
    auto s = bank.get(id); if (!s) return;
    const double barSec = p.bar() * p.secondsPerTick();
    if (track < 0) { track = 0; for (int t = 0; t < p.tracks; t++) { bool used = false; for (auto& c : p.clips) used |= c.track == t; for (auto& a : p.audio) used |= a.track == t; if (!used) { track = t; break; } if (t == p.tracks - 1) { track = p.tracks; p.tracks++; } } }
    us::AudioClip a; a.id = us::newId(); a.sample = id; a.name = s->name.substr(0, 24); a.track = track; a.start = startBar >= 0 ? startBar : 0; a.len = s->seconds() / barSec; a.bpm = p.bpm; a.stretch = false;
    p.audio.push_back(a); commit();
}

std::string Doc::addBus(const std::string& name, const std::string& kind) {
    us::Bus b; b.id = us::newId(); b.name = name; b.kind = kind;
    auto at = kind == "send" ? p.buses.end() : std::find_if(p.buses.begin(), p.buses.end(), [](auto& x) { return x.kind == "send"; });
    p.buses.insert(at, b); return b.id;
}
bool Doc::reaches(const std::string& from, const std::string& to) const {
    std::set<std::string> seen; std::function<bool(const std::string&)> go = [&](const std::string& f) {
        if (f == to) return true; if (!seen.insert(f).second) return false;
        if (auto* b = p.findBus(f)) for (auto& s : b->sends) if (go(s.to)) return true; return false; };
    return go(from);
}
void Doc::deleteChannels(const std::set<std::string>& ids) {
    p.channels.erase(std::remove_if(p.channels.begin(), p.channels.end(), [&](auto& c) { return ids.count(c.id) > 0; }), p.channels.end());
    for (auto& pt : p.patterns) for (auto& id : ids) pt.notes.erase(id);
    p.autos.erase(std::remove_if(p.autos.begin(), p.autos.end(), [&](auto& l) { for (auto& id : ids) if (l.target.rfind("ch:" + id + ":", 0) == 0 || l.target.rfind("plug:" + id + ":", 0) == 0) return true; return false; }), p.autos.end());
    p.links.erase(std::remove_if(p.links.begin(), p.links.end(), [&](auto& l) { for (auto& id : ids) if (l.target.rfind("ch:" + id + ":", 0) == 0 || l.target.rfind("plug:" + id + ":", 0) == 0) return true; return false; }), p.links.end());
    chSel.clear(); if (ids.count(ch) || !chan()) ch = p.channels.empty() ? "" : p.channels[0].id;
}
void Doc::ensureArrs() {
    if (p.arrs.empty()) { p.arrs.push_back({ us::newId(), "Arrangement", {}, {} }); p.arrCur = p.arrs[0].id; }
    bool ok = false; for (auto& a : p.arrs) ok |= a.id == p.arrCur; if (!ok) p.arrCur = p.arrs[0].id;
}
void Doc::switchArr(const std::string& id, bool keepPlaying) {
    ensureArrs(); if (id == p.arrCur) return; us::Project::Arr* cur = nullptr; us::Project::Arr* next = nullptr;
    for (auto& a : p.arrs) { if (a.id == p.arrCur) cur = &a; if (a.id == id) next = &a; } if (!next) return;
    if (eng.isPlaying() && !keepPlaying) eng.stop();
    if (cur) { cur->song = us::songToVar(p); if (p.arrMixer) cur->mixer = us::mixerToVar(p); }
    const int tracks = p.tracks; juce::var nv = next->song, nm = next->mixer; next->song = juce::var(); next->mixer = juce::var(); p.arrCur = id;
    if (nv.isObject()) us::songFromVar(p, nv); else { p.clips.clear(); p.audio.clear(); p.autos.clear(); p.markers.clear(); p.tracks = tracks; }
    if (p.arrMixer && nm.isObject()) us::mixerFromVar(p, nm);
    commit();
}
std::optional<Doc::Target> Doc::target(const std::string& t) {
    juce::StringArray parts; parts.addTokens(juce::String(t), ":", ""); if (parts.size() < 2) return std::nullopt;
    const std::string kind = parts[0].toStdString(), id = parts[1].toStdString(), key = parts.size() > 2 ? parts[2].toStdString() : "";
    Target r;
    if (kind == "master") { r.label = "Master pitch"; r.min = -12; r.max = 12; r.get = [this] { return p.masterPitch; }; r.set = [this](double v) { p.masterPitch = v; }; return r; }
    if (kind == "mix" && id == "xfade") { r.label = "Cross-fader"; r.min = 0; r.max = 1; r.get = [this] { return p.xfader; }; r.set = [this](double v) { p.xfader = juce::jlimit(0.0, 1.0, v); }; return r; }
    if (kind == "bus") { auto* b = bus(id); if (!b) return std::nullopt; r.label = juce::String(b->name) + (key == "pan" ? " pan" : " level"); r.min = key == "pan" ? -1 : 0; r.max = key == "pan" ? 1 : 1.25;
        r.get = [this, id, key] { auto* x = bus(id); return x ? (key == "pan" ? x->pan : x->vol) : 0.0; }; r.set = [this, id, key](double v) { if (auto* x = bus(id)) (key == "pan" ? x->pan : x->vol) = v; }; return r; }
    if (kind == "ch") { us::Channel* c = nullptr; for (auto& x : p.channels) if (x.id == id) c = &x; if (!c) return std::nullopt; r.label = juce::String(c->name) + (key == "pan" ? " pan" : " level"); r.min = key == "pan" ? -1 : 0; r.max = key == "pan" ? 1 : 1.25;
        r.get = [this, id, key] { for (auto& x : p.channels) if (x.id == id) return key == "pan" ? x.pan : x.vol; return 0.0; }; r.set = [this, id, key](double v) { for (auto& x : p.channels) if (x.id == id) (key == "pan" ? x.pan : x.vol) = v; }; return r; }
    if (kind == "fx" && parts.size() > 3) {
        auto* b = bus(id); if (!b) return std::nullopt; us::FxSlot* f = nullptr; for (auto& x : b->fx) if (x.id == key) f = &x; if (!f) return std::nullopt;
        const std::string prm = parts[3].toStdString(); const FxSpec* sp = fxSpec(f->type);
        if (sp) for (auto& q : sp->params) if (prm == q.k) { r.label = juce::String(b->name) + u8s(" · ") + sp->name + " " + q.label; r.min = q.lo; r.max = q.hi; }
        if (r.label.isEmpty()) { r.label = juce::String(b->name) + " " + prm; r.min = 0; r.max = 1; }
        r.get = [this, id, key, prm] { if (auto* x = bus(id)) for (auto& s : x->fx) if (s.id == key) return s.num(prm.c_str(), 0); return 0.0; };
        r.set = [this, id, key, prm](double v) { if (auto* x = bus(id)) for (auto& s : x->fx) if (s.id == key) s.p.set(juce::Identifier(prm), v); };
        return r;
    }
    if (kind == "plug" && key.size() > 1) {
        us::Channel* c = nullptr; for (auto& x : p.channels) if (x.id == id) c = &x; if (!c) return std::nullopt;
        r.label = juce::String(c->name) + " " + juce::String(key); r.min = 0; r.max = 1;
        if (auto pi = eng.plugin("ch:" + id)) for (auto& q : pi->info().params) if ("v" + std::to_string(q.id) == key) { r.label = juce::String(c->name) + u8s(" · ") + juce::String(q.name); r.min = q.min; r.max = q.max; }
        r.get = [this, id, key] { for (auto& x : p.channels) if (x.id == id && x.plug.isObject()) return (double)x.plug.getProperty(juce::Identifier(key), 0.0); return 0.0; };
        r.set = [this, id, key](double v) { for (auto& x : p.channels) if (x.id == id) editablePlug(x).getDynamicObject()->setProperty(juce::Identifier(key), v); };
        return r;
    }
    return std::nullopt;
}
void Doc::autoWrite(const std::string& t, double v) {
    if (!recAuto || !rec || !song || !eng.isPlaying()) return;
    auto* l = lane(t); if (!l) { us::AutoLane nl; nl.id = us::newId(); nl.target = t; p.autos.push_back(nl); l = &p.autos.back(); }
    const double tick = eng.positionTicks(), B = p.bar(), b = tick / B;
    // into the clip under the play position; past its end a clip being recorded grows, elsewhere a new one starts on the bar
    us::AutoClip* c = l->clipAt(b);
    if (!c) for (auto& z : l->clips) if (!z.mute && z.id == recAutoClip[t] && b >= z.start) { z.len = std::max(z.len, std::ceil(b + 1e-6) - z.start); c = &z; }
    if (!c) { us::AutoClip z; z.id = us::newId(); z.start = std::floor(b); z.len = 1;   // on the track its other clips use, else a free one
        z.track = -1; for (auto& o : l->clips) z.track = o.track; if (z.track < 0) z.track = p.freeTrack(z.start, z.start + 1); p.tracks = std::max(p.tracks, z.track + 1);
        l->clips.push_back(z); c = &l->clips.back(); }
    recAutoClip[t] = c->id; const double rel = tick - c->start * B, from = lastAutoTick[t] - c->start * B;
    // replace points the pass has moved over since the last write (recording overwrites), then add this one
    c->pts.erase(std::remove_if(c->pts.begin(), c->pts.end(), [&](const us::AutoPt& q) { return q.t > from && q.t <= rel; }), c->pts.end());
    c->pts.push_back({ rel, v }); c->sortPts();
    lastAutoTick[t] = tick; dirty = true;
}

us::Channel* Doc::chan() { for (auto& c : p.channels) if (c.id == ch) return &c; return p.channels.empty() ? nullptr : &p.channels[0]; }
us::Pattern* Doc::patt() { for (auto& x : p.patterns) if (x.id == pat) return &x; return p.patterns.empty() ? nullptr : &p.patterns[0]; }
// M = master, 1..n = inserts, A, B… = sends (state.js busLabel)
juce::String Doc::busLabel(const std::string& id) const {
    int ins = 0, snd = 0;
    for (auto& b : p.buses) {
        if (b.kind == "insert") ins++; else if (b.kind == "send") snd++;
        if (b.id == id) return b.kind == "master" ? "M" : b.kind == "send" ? juce::String::charToString((juce::juce_wchar)('A' + snd - 1)) : juce::String(ins);
    }
    return "M";
}

}   // namespace ui

#include "Presets.h"
namespace ui {
// The starter kit and the demo song (state.js kitProject / demoProject): drums, keys, bass and lead on their own buses.
us::Project demoProject() {
    us::Project P; P.name = "First Light"; P.bpm = 92; P.swing = 0.18; P.keyRoot = 9; P.keyScale = "minor";
    auto bus = [&](const std::string& name, const std::string& kind = "insert") { us::Bus b; b.id = kind == "master" ? "master" : us::newId(); b.name = name; b.kind = kind; P.buses.push_back(b); return b.id; };
    bus("Master", "master"); P.buses[0].vol = 0.9; P.buses[0].fx.push_back(newFx("limiter"));
    const auto d = bus("Drums"), k = bus("Keys"), b = bus("Bass"), l = bus("Lead"), sa = bus("Send A", "send"), sb = bus("Send B", "send");
    for (auto& x : P.buses) { if (x.id == sa) { x.fx.push_back(newFx("reverb")); x.fx.back().p.set("mix", 1.0); } if (x.id == sb) { x.fx.push_back(newFx("delay")); x.fx.back().p.set("mix", 1.0); }
        if (x.id == k) x.sends.push_back({ sa, 0.25 }); if (x.id == l) { x.sends.push_back({ sa, 0.2 }); x.sends.push_back({ sb, 0.25 }); } }
    static const char* cols[] = { "#ff7a59", "#ffb84d", "#e6d15a", "#7bd88f", "#45d0c4", "#5aa9ff", "#9d8cff", "#f277c6" };
    auto add = [&](const std::string& type, const std::string& name, const std::string& sample, const std::string& busId) { auto c = newChannel(P, type, name, sample); c.color = cols[P.channels.size() % 8]; c.bus = busId; P.channels.push_back(c); return &P.channels.back(); };
    add("sample", "Kick", "808:kick", d); add("sample", "Snare", "808:snare", d); add("sample", "Clap", "808:clap", d);
    { auto* c = add("sample", "Hat", "808:hat", d); c->choke = 1; c->vol = 0.6; } { auto* c = add("sample", "Open Hat", "808:ohat", d); c->choke = 1; c->vol = 0.55; }
    { auto* c = add("sample", "Keys", "inst:keys", k); c->gate = true; c->rel = 0.3; }
    for (auto& [n, fn] : synthPresets()) { if (std::string(n) == "Sub Bass") { auto* c = add("synth", "Bass", "inst:keys", b); fn(*c->synth); } }
    for (auto& [n, fn] : synthPresets()) { if (std::string(n) == "Soft Lead") { auto* c = add("synth", "Lead", "inst:keys", l); fn(*c->synth); c->vol = 0.6; } }
    std::vector<std::string> id; for (auto& c : P.channels) id.push_back(c.id);
    auto pat = [&](const std::string& name, double bars) { us::Pattern p; p.id = us::newId(); p.name = name; p.bars = bars; P.patterns.push_back(p); return P.patterns.size() - 1; };
    const size_t beat = pat("Beat", 1), chords = pat("Chords", 2), bassP = pat("Bass", 2), leadP = pat("Lead", 2);
    auto st = [&](size_t p, size_t ch, std::vector<int> steps, int n = 60, double v = 0.8, double dur = 1) { for (int s : steps) { us::Note x; x.id = us::newId(); x.t = s * us::STEP; x.d = dur * us::STEP; x.n = n; x.v = v; P.patterns[p].notes[id[ch]].push_back(x); } };
    st(beat, 0, { 0, 7, 10 }); st(beat, 1, { 4, 12 }); st(beat, 2, { 12 }, 60, 0.5); st(beat, 3, { 0, 4, 8, 12 }, 60, 0.8); st(beat, 3, { 2, 6, 10 }, 60, 0.5); st(beat, 4, { 14 }, 60, 0.7);
    for (int n : { 57, 60, 64, 67 }) st(chords, 5, { 0 }, n, 0.7, 15); for (int n : { 53, 57, 60, 64 }) st(chords, 5, { 16 }, n, 0.7, 15);
    st(bassP, 6, { 0 }, 45, 0.9, 3); st(bassP, 6, { 3, 6 }, 45, 0.7, 2); st(bassP, 6, { 10 }, 45, 0.8, 4); st(bassP, 6, { 16 }, 41, 0.9, 3); st(bassP, 6, { 19, 22 }, 41, 0.7, 2); st(bassP, 6, { 26 }, 41, 0.8, 3); st(bassP, 6, { 30 }, 43, 0.8, 2);
    st(leadP, 7, { 0 }, 76, 0.8, 5); st(leadP, 7, { 6 }, 74, 0.7, 2); st(leadP, 7, { 8 }, 72, 0.8, 6); st(leadP, 7, { 18 }, 69, 0.7, 4); st(leadP, 7, { 24 }, 72, 0.8, 4); st(leadP, 7, { 28 }, 76, 0.8, 4);
    auto clip = [&](size_t p, int track, double start, double len) { us::Clip c; c.id = us::newId(); c.pat = P.patterns[p].id; c.track = track; c.start = start; c.len = len; P.clips.push_back(c); };
    clip(beat, 0, 0, 8); clip(chords, 1, 0, 8); clip(bassP, 2, 2, 6); clip(leadP, 3, 4, 4);
    return P;
}
}   // namespace ui
