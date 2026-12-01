#include "Instruments.h"
#include <cmath>
#include <map>
#include <mutex>
#include <set>
#include <juce_dsp/juce_dsp.h>
#include "Analysis.h"

namespace us {

namespace {

// --- shared parts ----------------------------------------------------------------------------------------------------

// ADSR, sample by sample: linear attack, exponential decay and release
struct Env {
    double a = 0.01, d = 0.3, s = 0.7, r = 0.3, v = 0; int stage = 0;   // 0 attack, 1 decay / sustain, 2 release, 3 done
    double tick(double dt) {
        switch (stage) {
            case 0: v += dt / std::max(0.0005, a); if (v >= 1) { v = 1; stage = 1; } break;
            case 1: v = s + (v - s) * std::exp(-dt / std::max(0.001, d / 4)); break;
            case 2: v *= std::exp(-dt / std::max(0.001, r / 5)); if (v < 1e-4) { v = 0; stage = 3; } break;
            default: v = 0;
        }
        return v;
    }
    void release() { if (stage < 2) stage = 2; }
};

// a topology-preserving state-variable filter (low-pass / band-pass / high-pass at once)
struct Svf {
    double ic1 = 0, ic2 = 0;
    void run(double x, double fc, double res, double sr, double& lp, double& bp, double& hp) {
        const double g = std::tan(PI * std::min(fc, sr * 0.45) / sr), k = 2 - 1.96 * res, a1 = 1 / (1 + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const double v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2; lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    double lowpass(double x, double fc, double res, double sr) { double l, b, h; run(x, fc, res, sr, l, b, h); return l; }
};

struct DcBlock { double x1 = 0, y1 = 0; double tick(double x) { const double y = x - x1 + 0.9975 * y1; x1 = x; y1 = y; return y; } };

int pickOpt(const FxSlot& p, const char* k, std::initializer_list<const char*> opts) { const auto v = p.str(k, *opts.begin()); int i = 0; for (auto* o : opts) { if (v == o) return i; i++; } return 0; }

// The part every built-in instrument shares: pitch (bend, slides), the amplitude envelope, velocity, note length.
class EngineVoice : public Voice {
public:
    EngineVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o) {
        note = n; t0 = t; env.a = p.num("a", 0.005); env.d = p.num("d", 0.4); env.s = p.num("s", 0.7); env.r = p.num("r", 0.3);
        gain = std::pow(clampd(vel, 0, 1), 1.0 + p.num("vel", 0.6)) * p.num("gain", 0.7); gainNow = gain; bendBase = o.bend; bend.v = o.bend; relAt = dur >= 0 ? t + dur : 1e30; pan = o.pan; velocity = vel;
    }
    bool stereo() const override { return true; }
    void trim(double k) { trimK = k; gain *= k; gainNow = gain; }   // each instrument's own make-up, so all of them sit at about the regular synth's level
    // a setting moved while the note sounds: the note takes the new values from here on (the level glides there)
    void retune(const Channel& c) override {
        const FxSlot& p = c.inst; if (p.type.empty()) return;
        env.a = p.num("a", 0.005); env.d = p.num("d", 0.4); env.s = p.num("s", 0.7); if (!killed) env.r = p.num("r", 0.3);
        gain = std::pow(clampd(velocity, 0, 1), 1.0 + p.num("vel", 0.6)) * p.num("gain", 0.7) * trimK;
        params(p);
    }
    void release(double t) override { relAt = std::min(relAt, t); released = true; }
    void kill(double t) override { relAt = std::min(relAt, t); env.r = 0.01; killed = true; released = true; if (own && killedAt < 0) killedAt = std::max(t, t0); }
    void slide(int to, double t, double d) override { bend.glide(bendBase + (to - note) * 100.0, t, d); }
    void setBend(double cents) override { bend.v = cents; bend.ts = -1; }
    void render(float* L, float* R, float*, int n, double t, double sr) override {
        const double dt = 1 / sr, gk = 1 - std::exp(-1 / (0.005 * sr));
        for (int i = 0; i < n; i++, t += dt) {
            if (t < t0) continue; if (t >= end) break;
            double e; gainNow += (gain - gainNow) * gk;
            if (own) {   // the instrument shapes its own level (chips): the envelope here only fades a stolen voice
                if (t >= relAt && !keyOff) { keyOff = true; noteOff(); }
                if (killedAt >= 0) { e = std::max(0.0, 1 - (t - killedAt) / 0.01); if (e <= 0) { end = t; break; } } else e = 1;
                if (keyOff && finished()) { end = t; break; }
            } else {
                if (t >= relAt && env.stage < 2) env.release();
                e = env.tick(dt); if (env.stage == 3) { end = t; break; }
            }
            const double f = mtof(note) * std::exp2(bend.at(t) / 1200);
            double l = 0, r = 0; tick(f, e, t - t0, sr, l, r);
            float yl = (float)(l * e * gainNow), yr = (float)(r * e * gainNow); if (pan != 0) panStereo(yl, yr, pan);   // a per-note pan
            L[i] += yl; R[i] += yr;
        }
    }
protected:
    virtual void tick(double f, double env, double age, double sr, double& l, double& r) = 0;
    virtual void params(const FxSlot&) {}     // the instrument's own settings that can change under a sounding note
    virtual void noteOff() {}                 // own-envelope instruments: the key came up
    virtual bool finished() const { return false; }   // ... and their sound has died away
    bool own = false, keyOff = false, killed = false; double killedAt = -1, trimK = 1, gainNow = 0.5;
    Env env; double gain = 0.5, relAt = 1e30, bendBase = 0, pan = 0, velocity = 0.8; Glider bend;
};

// --- chaos: Attractor ------------------------------------------------------------------------------------------------
// Each oscillator is a chaotic system integrated in time, its speed set so its main rotation lands on the note's pitch:
// the Rossler spiral (tonal, folding into chaos as Chaos rises), the Lorenz butterfly (flips between two lobes: rough,
// unpredictable), and a Duffing spring driven at the note's frequency (pitched, with chaotic overtones). The second
// oscillator can be heard, can shake the first's level (AM) or its speed (FM); Evolve slowly sweeps the chaos amount.
class ChaosVoice : public EngineVoice {
    struct Sys { int kind = 0; double x = 0.1, y = 0, z = 0, ph = 0, chaos = 0.5; };
    Sys s1, s2; double ratio2 = 1.5, mix2 = 0.3, am = 0, fm = 0, evolve = 0.2, width = 0.5, cut = 6000, res = 0.2, fenv = 0.3, evPh = 0; Svf fl, fr; DcBlock dl, dr, dyl;
    static void step(Sys& s, double h, double chaos) {   // one integration step (midpoint), h in the system's own time
        auto deriv = [&](double x, double y, double z, double ph, double& dx, double& dy, double& dz) {
            switch (s.kind) {
                case 1: { const double rho = 20 + chaos * 26; dx = 10 * (y - x); dy = x * (rho - z) - y; dz = x * y - 8.0 / 3 * z; break; }   // Lorenz
                case 2: { const double gam = 0.15 + chaos * 0.45; dx = y; dy = -0.25 * y + x - x * x * x + gam * std::cos(ph); dz = 0; break; }   // Duffing (y = velocity)
                default: { const double c = 2.3 + chaos * 3.8; dx = -y - z; dy = x + 0.2 * y; dz = 0.2 + z * (x - c); }   // Rossler
            }
        };
        double dx, dy, dz; deriv(s.x, s.y, s.z, s.ph, dx, dy, dz);
        const double mx = s.x + dx * h / 2, my = s.y + dy * h / 2, mz = s.z + dz * h / 2;
        const double w = s.kind == 2 ? 1.2 : 0; deriv(mx, my, mz, s.ph + w * h / 2, dx, dy, dz);
        s.x += dx * h; s.y += dy * h; s.z += dz * h; s.ph += w * h; if (s.ph > 2 * PI) s.ph -= 2 * PI;
        if (!std::isfinite(s.x) || std::abs(s.x) > 1e4) { s.x = 0.1; s.y = 0; s.z = 0; }
    }
    static void advance(Sys& s, double f, double sr, double mul, double chaos) {
        const double natural = s.kind == 1 ? 8.5 : s.kind == 2 ? 1.2 : 1.03;   // the system's main angular frequency, in its own time
        double h = 2 * PI * f * mul / sr / natural; const double maxH = s.kind == 1 ? 0.004 : 0.04; const int n = std::min(64, (int)std::ceil(h / maxH)); h /= n;
        for (int k = 0; k < n; k++) step(s, h, chaos);
    }
    static double outX(const Sys& s) { return s.kind == 1 ? s.x * 0.05 : s.kind == 2 ? s.x * 0.7 : s.x * 0.085; }
    static double outY(const Sys& s) { return s.kind == 1 ? s.y * 0.038 : s.kind == 2 ? s.y * 0.55 : s.y * 0.085; }
public:
    ChaosVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o) : EngineVoice(p, n, vel, t, dur, o) {
        s1.kind = s2.kind = -1; params(p); evPh = globalRng().next();
    }
protected:
    static void start(Sys& s, int kind) { Rng& r = globalRng(); s.kind = kind; s.x = 0.1 + 0.05 * r.bi(); s.y = 0.05 * r.bi(); s.z = kind == 1 ? 20 : 0; if (kind == 1) { s.x = 1; s.y = 1; } }
    void params(const FxSlot& p) override {   // a different system starts from its own resting place
        const int k1 = pickOpt(p, "sys1", { "Rossler spiral", "Lorenz butterfly", "Duffing spring" }); int k2 = pickOpt(p, "sys2", { "Duffing spring", "Rossler spiral", "Lorenz butterfly" }); k2 = k2 == 0 ? 2 : k2 == 1 ? 0 : 1;
        if (k1 != s1.kind) start(s1, k1); if (k2 != s2.kind) start(s2, k2);
        s1.chaos = p.num("chaos1", 0.5); s2.chaos = p.num("chaos2", 0.3); ratio2 = std::pow(2.0, p.num("ratio2", 7) / 12); mix2 = p.num("mix2", 0.3); am = p.num("am", 0); fm = p.num("fm", 0.2);
        evolve = p.num("evolve", 0.2); width = p.num("width", 0.5); cut = p.num("cut", 6000); res = p.num("res", 0.2); fenv = p.num("fenv", 0.3);
    }
    void tick(double f, double e, double age, double sr, double& l, double& r) override {
        evPh += 0.13 / sr; const double ev = evolve * 0.5 * std::sin(2 * PI * evPh);
        advance(s2, f * ratio2, sr, 1, juce::jlimit(0.0, 1.0, s2.chaos + ev));
        const double o2 = outX(s2);
        advance(s1, f, sr, std::max(0.05, 1 + fm * 2.5 * o2), juce::jlimit(0.0, 1.0, s1.chaos + ev));
        double a = outX(s1), b = outY(s1);
        if (am > 0) { const double k = 1 + am * o2 * 2; a *= k / (1 + am); b *= k / (1 + am); }
        const double sx = dl.tick(a * (1 - mix2 * 0.5) + o2 * mix2), sy = dyl.tick(b * (1 - mix2 * 0.5) + o2 * mix2);
        const double fc = cut * std::exp2(fenv * 5 * e) ; (void)age;
        l = fl.lowpass(std::tanh(sx), fc, res, sr); r = fr.lowpass(std::tanh(sx * (1 - width) + sy * width), fc, res, sr);
    }
};

// --- model: Resonator --------------------------------------------------------------------------------------------------
// Physical models of three ways to make a body sing, then a resonant body and a subtractive filter:
//   bowed string - a string as two travelling-wave delays either side of the bow; the bow grabs and slips (a friction
//                  curve), Pressure is how hard it presses, Position where it sits between bridge and nut
//   blown pipe   - a bore (a delay) with a reed at one end: breath pressure against the reflected wave opens and closes
//                  the reed; Noise adds breath, the pipe's damping darkens it
//   struck metal - eight resonant modes of a bar or bell, tuned and stretched by Inharmonic, struck at Position by a
//                  mallet whose Hardness is Pressure
// The body adds four fixed resonances (a box) sized by Body size.
class ResonatorVoice : public EngineVoice {
    int model = 0; double pressure = 0.5, position = 0.12, damp = 0.4, inharm = 0.3, noise = 0.1, body = 0.4, bsize = 0.5, vib = 0.1, cut = 8000, res = 0.1, fenv = 0;
    DelayLine neck, bridge, bore; double brLp = 0, boreLp = 0, vibPh = 0; Rng rng{ 0x51A7 };
    struct Mode { double b1 = 0, b2 = 0, y1 = 0, y2 = 0, amp = 0; } modes[8]; bool struck = false;
    Biquad bodyF[4]; Svf fl; DcBlock dc; double srV = 48000, bodyAt = -1;
public:
    ResonatorVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o, double sr) : EngineVoice(p, n, vel, t, dur, o) {
        srV = sr; for (auto& bq : bodyF) bq.type = FilterType::Bandpass; params(p);
        neck.init((size_t)(sr / 20) + 8); bridge.init((size_t)(sr / 20) + 8); bore.init((size_t)(sr / 20) + 8);
        {   // modal metal (worked out for every model, so switching to it under a held note strikes at once): ratios between a free bar and a bell, stretched
            const double bar[8] = { 1, 2.756, 5.404, 8.933, 13.34, 18.64, 24.81, 31.87 }, bell[8] = { 1, 2.0, 2.4, 3.0, 4.07, 5.43, 6.8, 8.2 };
            const double f0 = mtof(n), decay = 0.3 + (1 - damp) * 5;
            for (int k = 0; k < 8; k++) {
                const double ratio = bell[k] + (bar[k] - bell[k]) * inharm, f = f0 * ratio; auto& m = modes[k];
                if (f > sr * 0.45) { m.amp = 0; continue; }
                const double rr = std::exp(-1 / (sr * decay / (1 + k * (0.4 + damp)))); m.b1 = 2 * rr * std::cos(2 * PI * f / sr); m.b2 = -rr * rr;
                m.amp = std::abs(std::sin(PI * (k + 1) * (0.05 + position * 0.9))) / (1 + k * 0.3) * (1 + pressure * k * 0.15);
            }
        }
    }
protected:
    void params(const FxSlot& p) override {
        const int m = pickOpt(p, "model", { "bowed string", "blown pipe", "struck metal" }); if (m != model && m == 2) struck = false; model = m;
        pressure = p.num("pressure", 0.5); position = p.num("position", 0.12); damp = p.num("damp", 0.4);
        inharm = p.num("inharm", 0.3); noise = p.num("noise", 0.1); body = p.num("body", 0.4); bsize = p.num("bsize", 0.5); vib = p.num("vib", 0.1); cut = p.num("cut", 8000); res = p.num("res", 0.1); fenv = p.num("fenv", 0);
        if (bsize != bodyAt) { bodyAt = bsize; const double bf[4] = { 220, 410, 980, 2400 }, bq[4] = { 6, 8, 10, 7 }; for (int k = 0; k < 4; k++) bodyF[k].set(srV, bf[k] * (0.5 + bsize), bq[k], 0); }
    }
    void tick(double f, double e, double age, double sr, double& l, double& r) override {
        vibPh += 5.2 / sr; const double fv = f * (1 + vib * 0.006 * std::sin(2 * PI * vibPh) * std::min(1.0, age * 2));
        double y = 0;
        if (model == 0) {   // bowed string
            const double base = std::max(4.0, sr / fv - 0.45), beta = 0.03 + position * 0.45;
            const double bridgeOut = bridge.read(std::max(1.0, base * beta)), neckOut = neck.read(std::max(1.0, base * (1 - beta)));
            brLp += (bridgeOut - brLp) * (0.35 + (1 - damp) * 0.6); const double bridgeRefl = -brLp * 0.995, nutRefl = -neckOut;
            const double stringVel = bridgeRefl + nutRefl, bowVel = (0.03 + 0.22 * pressure) * e, dv = bowVel - stringVel;
            const double slope = 5 - pressure * 4, ft = std::min(1.0, std::pow(std::abs(dv * slope) + 0.75, -4)), nv = dv * ft;
            neck.push((float)(bridgeRefl + nv)); bridge.push((float)(nutRefl + nv)); y = bridgeOut * 3;
        } else if (model == 1) {   // blown pipe (reed)
            const double d = std::max(2.0, sr / fv * 0.5 - 0.45); const double out = bore.read(d);
            boreLp += (out - boreLp) * (0.3 + (1 - damp) * 0.65);
            const double breath = e * (0.45 + pressure * 0.5) * (1 + noise * 0.4 * rng.bi()), pd = -0.95 * boreLp - breath;
            const double reed = juce::jlimit(-1.0, 1.0, 0.7 - 0.3 * pd);
            bore.push((float)(breath + pd * reed)); y = out * 1.4;
        } else {   // struck metal
            double ex = 0; if (!struck) { struck = true; ex = 1; }
            const double click = age < 0.003 * (1.5 - pressure) ? rng.bi() * pressure : 0;
            for (auto& m : modes) { if (m.amp == 0) continue; const double v = m.b1 * m.y1 + m.b2 * m.y2 + (ex + click) * m.amp * 0.1; m.y2 = m.y1; m.y1 = v; y += v; }
            y *= 2;
        }
        double b = 0; for (auto& bq : bodyF) b += bq.tick(y);
        y = dc.tick(y * (1 - body * 0.6) + b * body * 1.5);
        y = fl.lowpass(std::tanh(y), cut * std::exp2(fenv * 4 * e), res, sr);
        l = r = y;
    }
};

// --- chip: Handheld chip ------------------------------------------------------------------------------------------------
// The sound chip of a well-known 1989 handheld, at register level: a pulse voice (duty 12.5 / 25 / 50 / 75 %, the volume
// envelope that steps every n/64 s, the frequency sweep), the wave voice (32 four-bit samples) and the noise voice (a 15-
// or 7-bit shift register). Pitches come from the chip's 11-bit frequency register, so high notes are slightly out of
// tune exactly as on the hardware; levels are 4-bit; the output runs through the console's coupling capacitor.
class ChipVoice : public EngineVoice {
    int voice = 0, duty = 2, vol0 = 15, envDir = 0, envStep = 2, sweepPace = 0, sweepDir = 0, sweepShift = 0, noiseWidth = 15, waveSet = 0;
    int vol = 15; double envClock = 0, sweepClock = 0; int freqReg = 0; double ph = 0; uint16_t lfsr = 0x7FFF; double cap = 0, capK = 0.999;
    uint8_t wave[32] = {}; double noiseHz = 1000, noiseF = -1; bool muted = false;
    static int regFor(double f, double clock) { return juce::jlimit(0, 2047, (int)std::lround(2048 - clock / std::max(1.0, f))); }
public:
    ChipVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o, double sr) : EngineVoice(p, n, vel, t, dur, o) {
        own = true; waveSet = -1; params(p); vol = vol0; capK = std::pow(0.999958, 4194304.0 / sr);
    }
protected:
    // every setting is a register a game could rewrite under a playing note: a new Volume restarts the envelope there
    void params(const FxSlot& p) override {
        voice = pickOpt(p, "voice", { "pulse", "wave", "noise" }); duty = pickOpt(p, "duty", { "50 %", "25 %", "12.5 %", "75 %" }); duty = duty == 0 ? 2 : duty == 1 ? 1 : duty == 2 ? 0 : 3;
        const int v0 = (int)std::lround(p.num("vol", 15)); if (v0 != vol0 && !keyOff) { vol = v0; envClock = 0; } vol0 = v0;
        envDir = pickOpt(p, "envdir", { "down", "up" }); envStep = (int)std::lround(p.num("envstep", 2));
        sweepPace = (int)std::lround(p.num("sweep", 0)); sweepDir = pickOpt(p, "sweepdir", { "up", "down" }); sweepShift = (int)std::lround(p.num("shift", 2));
        noiseWidth = pickOpt(p, "width", { "15-bit", "7-bit" }) ? 7 : 15; const int ws = pickOpt(p, "wave", { "triangle", "saw", "square", "sine", "organ", "buzz" }); if (ws == waveSet) return; waveSet = ws;
        for (int i = 0; i < 32; i++) { const double x = i / 32.0; double v;
            switch (waveSet) { case 1: v = x; break; case 2: v = x < 0.5 ? 1 : 0; break; case 3: v = 0.5 + 0.5 * std::sin(2 * PI * x); break;
                case 4: v = 0.5 + 0.25 * std::sin(2 * PI * x) + 0.15 * std::sin(4 * PI * x) + 0.1 * std::sin(6 * PI * x); break; case 5: v = (i * 7 % 16) / 15.0; break; default: v = 1 - std::abs(2 * x - 1); }
            wave[i] = (uint8_t)juce::jlimit(0, 15, (int)std::lround(v * 15)); }
    }
protected:
    void noteOff() override { vol = 0; }   // the voice is switched off at once, as a game would
    bool finished() const override { return vol == 0 && std::abs(cap) < 1e-4; }
    void tick(double f, double, double, double sr, double& l, double& r) override {
        const double dt = 1 / sr;
        if (envStep > 0 && !keyOff) { envClock += dt; const double per = envStep / 64.0; while (envClock >= per) { envClock -= per; vol = juce::jlimit(0, 15, vol + (envDir ? 1 : -1)); } }
        double dac = 0;
        if (voice == 0) {
            if (freqReg == 0) freqReg = regFor(f, 131072);
            if (sweepPace > 0) { sweepClock += dt; const double per = sweepPace / 128.0; while (sweepClock >= per) { sweepClock -= per; const int d = freqReg >> sweepShift; const int nf = sweepDir ? freqReg - d : freqReg + d; if (nf > 2047) { muted = true; } else freqReg = std::max(0, nf); } }
            else freqReg = regFor(f, 131072);   // follows bends and slides when not sweeping
            const double hz = 131072.0 / (2048 - freqReg), inc = hz / sr; const double hi = duty == 0 ? 0.125 : duty == 1 ? 0.25 : duty == 2 ? 0.5 : 0.75;
            // the share of this output sample the pulse spends high (a box filter: some of the aliasing goes)
            const double a = ph, b = ph + inc; double high = 0; for (double c0 = std::floor(a); c0 < b; c0 += 1) { const double s0 = std::max(a, c0), s1 = std::min(b, c0 + hi); if (s1 > s0) high += s1 - s0; }
            ph = b - std::floor(b); dac = muted ? 0 : (high / inc) * vol;
        } else if (voice == 1) {
            const int reg = regFor(f, 65536); const double hz = 65536.0 / (2048 - reg); ph += hz / sr; ph -= std::floor(ph);
            const int volShift = vol >= 12 ? 0 : vol >= 6 ? 1 : vol >= 3 ? 2 : 4;   // the wave voice has only 100 / 50 / 25 % / off
            dac = (wave[(int)(ph * 32) & 31] >> volShift) * (vol > 0 ? 1 : 0);
        } else {
            // noise: the shift register clocked at a rate from divisor and shift, the nearest to the note (a higher note: a faster clock)
            if (f != noiseF) { noiseF = f; const double want = f * 8; double bestErr = 1e9, bestHz = 1000;
            for (int s = 0; s < 14; s++) for (int d = 0; d < 8; d++) { const double hz = 524288.0 / (d == 0 ? 0.5 : d) / std::pow(2.0, s + 1); const double err = std::abs(std::log(hz / want)); if (err < bestErr) { bestErr = err; bestHz = hz; } }
            noiseHz = bestHz; } ph += noiseHz / sr;
            while (ph >= 1) { ph -= 1; const int bit = (lfsr ^ (lfsr >> 1)) & 1; lfsr = (uint16_t)((lfsr >> 1) | (bit << 14)); if (noiseWidth == 7) lfsr = (uint16_t)((lfsr & ~0x40) | (bit << 6)); }
            dac = (~lfsr & 1) * vol;
        }
        const double out = dac / 15.0;   // 0..1: a positive offset, which the capacitor takes out
        const double y = out - cap; cap = out - (out - cap) * capK; l = r = y * 0.9;
    }
};

// --- fm: FM chip -----------------------------------------------------------------------------------------------------------
// A four-operator FM chip of a well-known 16-bit console, emulated the way the chip computes: a 20-bit phase per operator,
// a quarter-wave log-sine table and an exponent table (output in 14 bits), envelopes in the chip's own units (attack,
// first decay, sustain level, second decay, release on rates 0-31 / 0-15), total level in 0.75 dB steps, feedback on
// operator 1, the eight algorithms, the LFO's tremolo and vibrato, run at the chip's sample rate (about 53.3 kHz), then
// a 9-bit DAC (and, if chosen, its zero-crossing distortion) and the first model's low-pass.
class FmChipVoice : public EngineVoice {
    static constexpr double CHIP = 7670453.0 / 144;
    struct Op { int mul = 1, dt = 0, tl = 0, ar = 31, d1r = 0, d1l = 0, d2r = 0, rr = 7; uint32_t ph = 0; int att = 1023, stage = 0; int out = 0; };
    Op op[4]; int alg = 0, fb = 0; int fbHist[2] = {}; double lfoHz = 0, lfoPh = 0; int ams = 0, fms = 0; bool ladder = true, model1 = true; uint32_t egCnt = 0;
    double acc = 0, last = 0, cur = 0, lpS = 0; bool off = false;
    static const std::vector<int>& logsin() { static std::vector<int> t = [] { std::vector<int> v(256); for (int i = 0; i < 256; i++) v[(size_t)i] = (int)std::lround(-std::log2(std::sin((i + 0.5) * PI / 2 / 256)) * 256); return v; }(); return t; }
    static const std::vector<int>& exptab() { static std::vector<int> t = [] { std::vector<int> v(256); for (int i = 0; i < 256; i++) v[(size_t)i] = (int)std::lround((std::pow(2.0, i / 256.0) - 1) * 1024); return v; }(); return t; }
    static int opOut(uint32_t phase, int mod, int att) {   // phase 20-bit, mod in phase units of the 10-bit table, att 0..4095 (+ more is silence)
        const int idx = (int)(((phase >> 10) + (uint32_t)mod) & 1023); const int q = idx & 255; const int ls = logsin()[(size_t)((idx & 256) ? 255 - q : q)];
        const int a = ls + (att << 2); const int ip = a & 255, sh = a >> 8; if (sh > 12) return 0;
        const int v = ((exptab()[(size_t)(255 - ip)] + 1024) << 1) >> sh;   // 13 bits of magnitude
        return (idx & 512) ? -v : v;
    }
    void egTick(Op& o) {   // every third chip sample
        int rate = o.stage == 0 ? o.ar * 2 : o.stage == 1 ? o.d1r * 2 : o.stage == 2 ? o.d2r * 2 : o.rr * 4 + 2;
        if (rate == 0) return; rate = std::min(63, rate + (note / 12));   // a little key scaling
        const int shift = std::max(0, 11 - rate / 4); if (egCnt & ((1u << shift) - 1)) return;
        const int inc = rate >= 48 ? 1 << ((rate - 44) / 4) : 1 + ((rate & 3) && ((egCnt >> shift) & 1) ? 1 : 0);
        if (o.stage == 0) { if (rate >= 62) o.att = 0; else o.att += (~o.att * inc) >> 4; if (o.att <= 0) { o.att = 0; o.stage = 1; } }
        else { o.att = std::min(1023, o.att + inc); if (o.stage == 1 && o.att >= (o.d1l == 15 ? 1023 : o.d1l << 5)) o.stage = 2; }
    }
    double chipSample(double f) {
        egCnt++; const bool egNow = egCnt % 3 == 0;
        lfoPh += lfoHz / CHIP; lfoPh -= std::floor(lfoPh); const double tri = 1 - std::abs(2 * lfoPh - 1);
        static const double fmsDepth[8] = { 0, 3.4, 6.7, 10, 14, 20, 40, 80 }; static const int amsDepth[4] = { 0, 15, 63, 127 };   // cents; attenuation units
        const double vib = std::exp2(fmsDepth[fms] * (2 * tri - 1) * (lfoHz > 0 ? 1 : 0) / 1200); const int trem = lfoHz > 0 ? (int)(amsDepth[ams] * tri) : 0;
        int o[4];
        auto run = [&](int k, int mod) {
            Op& p = op[k]; if (egNow) egTick(p);
            const double ratio = p.mul == 0 ? 0.5 : p.mul; const double hz = f * ratio * vib + p.dt * f * 0.0007;
            p.ph = (p.ph + (uint32_t)(hz * 1048576.0 / CHIP)) & 0xFFFFF;
            const int att = std::min(4095, p.att + (p.tl << 3) + trem); p.out = opOut(p.ph, mod, att >= 1023 + (127 << 3) ? 4095 : att); return p.out;
        };
        const int fbMod = fb ? (fbHist[0] + fbHist[1]) >> (10 - fb) : 0;
        o[0] = run(0, fbMod); fbHist[1] = fbHist[0]; fbHist[0] = o[0];
        const auto m = [](int v) { return v >> 1; };
        int outSum = 0;
        switch (alg) {
            case 0: o[1] = run(1, m(o[0])); o[2] = run(2, m(o[1])); o[3] = run(3, m(o[2])); outSum = o[3]; break;
            case 1: o[1] = run(1, 0); o[2] = run(2, m(o[0] + o[1])); o[3] = run(3, m(o[2])); outSum = o[3]; break;
            case 2: o[1] = run(1, 0); o[2] = run(2, m(o[1])); o[3] = run(3, m(o[0] + o[2])); outSum = o[3]; break;
            case 3: o[1] = run(1, m(o[0])); o[2] = run(2, 0); o[3] = run(3, m(o[1] + o[2])); outSum = o[3]; break;
            case 4: o[1] = run(1, m(o[0])); o[2] = run(2, 0); o[3] = run(3, m(o[2])); outSum = o[1] + o[3]; break;
            case 5: o[1] = run(1, m(o[0])); o[2] = run(2, m(o[0])); o[3] = run(3, m(o[0])); outSum = o[1] + o[2] + o[3]; break;
            case 6: o[1] = run(1, m(o[0])); o[2] = run(2, 0); o[3] = run(3, 0); outSum = o[1] + o[2] + o[3]; break;
            default: o[1] = run(1, 0); o[2] = run(2, 0); o[3] = run(3, 0); outSum = o[0] + o[1] + o[2] + o[3];
        }
        outSum = juce::jlimit(-8192, 8191, outSum);
        int dac = (outSum >> 5);   // the 9-bit DAC
        double y = dac / 256.0; if (ladder) y += (dac >= 0 ? 0.5 : -0.5) / 256;   // its step at the zero crossing
        return y;
    }
public:
    FmChipVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o, double) : EngineVoice(p, n, vel, t, dur, o) {
        own = true; params(p); for (auto& q : op) { q.att = 1023; q.stage = 0; }
    }
protected:
    void params(const FxSlot& p) override {   // the chip's registers: rewritten under a playing note, each operator keeps where its envelope is
        alg = juce::jlimit(0, 7, (int)std::lround(p.num("alg", 4))); fb = juce::jlimit(0, 7, (int)std::lround(p.num("fb", 5)));
        static const double lfoT[8] = { 3.98, 5.56, 6.02, 6.37, 6.88, 9.63, 48.1, 72.2 }; const int lf = (int)std::lround(p.num("lfo", 0)); lfoHz = lf > 0 ? lfoT[std::min(7, lf - 1)] : 0;
        ams = juce::jlimit(0, 3, (int)std::lround(p.num("ams", 0))); fms = juce::jlimit(0, 7, (int)std::lround(p.num("fms", 0))); ladder = p.str("ladder", "on") == "on"; model1 = p.str("lowpass", "on") == "on";
        for (int k = 0; k < 4; k++) { const std::string s = std::to_string(k + 1); auto& q = op[k];
            auto I = [&](const char* nm, double def) { return (int)std::lround(p.num((nm + s).c_str(), def)); };
            const int defTl[4] = { 30, 20, 25, 0 }; q.mul = I("mul", k == 0 ? 2 : 1); q.dt = I("dt", 0); q.tl = I("tl", defTl[k]); q.ar = I("ar", 31); q.d1r = I("d1r", 8); q.d1l = I("d1l", 3); q.d2r = I("d2r", 2); q.rr = I("rr", 7); }
    }
    void noteOff() override { for (auto& q : op) q.stage = 3; }
    bool finished() const override { for (auto& q : op) if (q.att < 1000) return false; return true; }
    void tick(double f, double, double, double sr, double& l, double& r) override {
        acc += CHIP / sr;   // chip samples to run for this output sample; linear between the last two
        while (acc >= 1) { acc -= 1; last = cur; cur = chipSample(f); }
        double y = last + (cur - last) * acc;
        if (model1) { lpS += (y - lpS) * (1 - std::exp(-2 * PI * 9000 / sr)); y = lpS; }
        l = r = y * 1.6;
    }
};

// --- prepared data: analysed sounds and decoded images, made on the message thread, read by voices -----------------------
struct Partials {   // a sound's partials over time: ratio to the fundamental, and amplitude per 10 ms frame
    static constexpr int K = 48; int frames = 1; double frameSec = 0.01; std::vector<float> ratio = std::vector<float>(K, 1.f), amp;
};
struct Image { static constexpr int W = 128, H = 64; std::vector<float> px = std::vector<float>((size_t)W * H, 0.f); };   // 0..1, row by row
struct DataStore { std::mutex mu; std::map<std::string, std::shared_ptr<const Partials>> partials; std::map<std::string, std::shared_ptr<const Image>> images; };
DataStore& store() { static DataStore s; return s; }
template <class T> std::shared_ptr<const T> lookup(std::map<std::string, std::shared_ptr<const T>>& m, const std::string& key) {   // audio thread: never waits
    std::unique_lock<std::mutex> lk(store().mu, std::try_to_lock); if (!lk.owns_lock()) return {};
    auto it = m.find(key); return it == m.end() ? nullptr : it->second;
}
const std::vector<float>& sineTab() { static std::vector<float> t = [] { std::vector<float> v(4097); for (int i = 0; i <= 4096; i++) v[(size_t)i] = (float)std::sin(2 * PI * i / 4096); return v; }(); return t; }
inline double fsin(double ph) { ph -= std::floor(ph); const double x = ph * 4096; const int i = (int)x; const double f = x - i; const auto& t = sineTab(); return t[(size_t)i] + (t[(size_t)i + 1] - t[(size_t)i]) * f; }   // ph in cycles

std::shared_ptr<Partials> sawPartials() { auto p = std::make_shared<Partials>(); p->amp.assign(Partials::K, 0.f); for (int k = 0; k < Partials::K; k++) { p->ratio[(size_t)k] = (float)(k + 1); p->amp[(size_t)k] = (float)(0.5 / (k + 1)); } return p; }
std::shared_ptr<Partials> analysePartials(const Sample& s) {
    auto mono = toMono(s); const double sr = s.sr; if (mono.size() < 4096) return sawPartials();
    double note = -1; { std::vector<float> head(mono.begin(), mono.begin() + (long)std::min(mono.size(), (size_t)(sr * 1.0))); note = pitchOf(head, sr); }
    constexpr int FN = 4096; const int hop = (int)(sr * 0.01); juce::dsp::FFT fft(12); std::vector<float> win(FN), work(2 * FN);
    for (int i = 0; i < FN; i++) win[(size_t)i] = (float)(0.5 - 0.5 * std::cos(2 * PI * i / FN));
    double f0 = mtof(note > 0 ? note : 60);
    if (note <= 0) {   // no clear pitch (drums, noises): the strongest peak of the opening, above 30 Hz, is taken as the fundamental
        std::fill(work.begin(), work.end(), 0.f); for (int i = 0; i < FN && (size_t)i < mono.size(); i++) work[(size_t)i] = mono[(size_t)i] * win[(size_t)i];
        fft.performFrequencyOnlyForwardTransform(work.data(), true); int bb = 0; float bm = 0; for (int b = (int)(30.0 / sr * FN) + 1; b < FN / 2; b++) if (work[(size_t)b] > bm) { bm = work[(size_t)b]; bb = b; }
        if (bb > 0) f0 = bb * sr / FN;
    }
    const size_t maxLen = std::min(mono.size(), (size_t)(sr * 6)); const int frames = std::max(1, (int)((maxLen > FN ? maxLen - FN : 0) / hop) + 1);
    auto p = std::make_shared<Partials>(); p->frames = frames; p->frameSec = hop / sr; p->amp.assign((size_t)frames * Partials::K, 0.f);
    std::vector<double> fsum(Partials::K, 0), wsum(Partials::K, 0);
    for (int fr = 0; fr < frames; fr++) {
        std::fill(work.begin(), work.end(), 0.f); for (int i = 0; i < FN; i++) { const size_t j = (size_t)fr * hop + i; work[(size_t)i] = j < mono.size() ? mono[j] * win[(size_t)i] : 0.f; }
        fft.performFrequencyOnlyForwardTransform(work.data(), true);
        for (int k = 0; k < Partials::K; k++) {
            const double want = f0 * (k + 1); if (want > sr * 0.45) break;
            const int b0 = (int)(want * 0.97 / sr * FN), b1 = (int)(want * 1.03 / sr * FN) + 1; int bb = b0; float bm = 0;
            for (int b = std::max(1, b0); b <= std::min(FN / 2 - 1, b1); b++) if (work[(size_t)b] > bm) { bm = work[(size_t)b]; bb = b; }
            const float a = bm * 4.0f / FN; p->amp[(size_t)fr * Partials::K + k] = a;
            fsum[(size_t)k] += bb * sr / FN / f0 * a; wsum[(size_t)k] += a;
        }
    }
    for (int k = 0; k < Partials::K; k++) p->ratio[(size_t)k] = (float)(wsum[(size_t)k] > 1e-9 ? fsum[(size_t)k] / wsum[(size_t)k] : k + 1);
    return p;
}
std::shared_ptr<Image> decodeImage(const std::string& b64, int which) {
    auto im = std::make_shared<Image>(); juce::MemoryOutputStream mo; bool ok = !b64.empty() && juce::Base64::convertFromBase64(mo, juce::String(b64)) && mo.getDataSize() >= (size_t)Image::W * Image::H;
    if (ok) { auto* d = (const uint8_t*)mo.getData(); for (size_t i = 0; i < im->px.size(); i++) im->px[i] = d[i] / 255.f; return im; }
    for (int y = 0; y < Image::H; y++) for (int x = 0; x < Image::W; x++) {   // no picture yet: a default to play with
        const double u = (double)x / Image::W, v = (double)y / Image::H; double val;
        if (which == 0) val = 0.5 + 0.5 * std::sin(2 * PI * u * (1 + v * 7)) * std::cos(2 * PI * v * 2);
        else val = ((x / 8 + y / 4) % 3 == 0 ? 0.9 : 0.15) * (0.5 + 0.5 * std::sin(u * 13 + v * 5));
        im->px[(size_t)y * Image::W + x] = (float)juce::jlimit(0.0, 1.0, val); }
    return im;
}
std::string imgKey(const std::string& b64, int which) { return std::to_string(std::hash<std::string>{}(b64)) + "#" + std::to_string(which); }

// --- partials: Partials ----------------------------------------------------------------------------------------------------
// Additive resynthesis: a sound's partials, measured frame by frame, are played back as 48 sine waves at the note's pitch
// and can be bent one by one: Stretch spreads them (bell-like) or squeezes them, Shift moves them all by Hz (inharmonic),
// Odd / even weighs one set against the other, Tilt brightens or darkens, FM wobbles every partial with a modulator, and
// each partial gets its own place in the stereo field, slowly circling at Orbit speed. Speed plays the analysis faster or
// slower; Sustain freezes it at a point while the key is held. Without a sound it starts from a sawtooth's partials.
class PartialsVoice : public EngineVoice {
    std::shared_ptr<const Partials> P; std::string smp; int K = 48, ctl = 0, tries = 0; double speed = 1, susAt = 0.3, stretch = 0, shift = 0, oddEven = 0, tilt = 0, fmAmt = 0, fmRatio = 2, spread = 0.7, orbit = 0.2;
    double ph[Partials::K] = {}, pan0[Partials::K] = {}, gainK[Partials::K] = {}, rat[Partials::K] = {}, fmPh = 0, orbPh = 0, pos = 0;
    // worked out every 32 samples (the analysis moves in 10 ms frames, the orbit slowly): each partial's step and its
    // level in each ear, gliding from the last values so nothing steps
    float inc[Partials::K] = {}, gl[Partials::K] = {}, gr[Partials::K] = {}, dgl[Partials::K] = {}, dgr[Partials::K] = {}, fmw[Partials::K] = {};
    void setup() {
        for (int k = 0; k < K; k++) { rat[k] = std::pow((double)P->ratio[(size_t)k], 1 + stretch * 0.25); fmw[k] = (float)(0.05 * (k + 1) / K * 4); }
    }
public:
    PartialsVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o) : EngineVoice(p, n, vel, t, dur, o) {
        smp = p.str("sample", ""); if (!smp.empty()) P = lookup(store().partials, smp);
        Rng& r = globalRng(); for (int k = 0; k < Partials::K; k++) { ph[k] = r.next(); pan0[k] = (k % 2 ? 1 : -1) * (0.3 + 0.7 * r.next()); }
        params(p);
        if (smp.empty() || P) { if (!P) { static std::shared_ptr<const Partials> saw = sawPartials(); P = saw; } setup(); }
    }
protected:
    void params(const FxSlot& p) override {
        K = juce::jlimit(1, Partials::K, (int)std::lround(p.num("count", 48))); speed = p.num("speed", 1); susAt = p.num("sus", 0.3); stretch = p.num("stretch", 0); shift = p.num("shift", 0);
        oddEven = p.num("oddeven", 0); tilt = p.num("tilt", 0); fmAmt = p.num("fm", 0); fmRatio = p.num("fmratio", 2); spread = p.num("spread", 0.7); orbit = p.num("orbit", 0.2);
        for (int k = 0; k < Partials::K; k++) {
            const double oe = (k % 2 == 0) ? 1 + std::min(0.0, oddEven) : 1 - std::max(0.0, oddEven);   // k even = odd harmonic (1st, 3rd...)
            gainK[k] = oe * dbToGain(tilt * std::log2(k + 1.0)); }
        for (int k = K; k < Partials::K; k++) { dgl[k] = -gl[k] / 32; dgr[k] = -gr[k] / 32; }   // partials taken away fade out
        if (P) setup();
    }
    void tick(double f, double, double age, double sr, double& l, double& r) override {
        if (!P) {   // the sound's analysis was busy being stored: look again (for up to half a second, then a plain sawtooth)
            if (++tries % 256 == 1) P = lookup(store().partials, smp);
            if (!P && tries > (int)(sr * 0.5)) { static std::shared_ptr<const Partials> saw = sawPartials(); P = saw; }
            if (!P) { l = r = 0; return; } setup();
        }
        const int frames = P->frames; const double stopAt = susAt * (frames - 1); const bool held = t0 + age < relAt;
        pos = std::min((double)frames - 1, pos + speed / (P->frameSec * sr)); if (held && pos > stopAt) pos = stopAt;   // Sustain: the analysis waits there while the key is down
        if (ctl-- <= 0) {
            ctl = 31; const int f0 = (int)pos; const int f1 = std::min(frames - 1, f0 + 1); const double fr = pos - f0; orbPh += orbit * 32 / sr;
            for (int k = 0; k < K; k++) {
                const double hz = f * rat[k] + shift; double a = 0;
                if (hz > 0 && hz < sr * 0.45) a = (P->amp[(size_t)f0 * Partials::K + k] * (1 - fr) + P->amp[(size_t)f1 * Partials::K + k] * fr) * gainK[k];
                inc[k] = (float)(std::max(0.0, hz) / sr);
                const double pn = juce::jlimit(-1.0, 1.0, pan0[k] * spread * std::cos(2 * PI * (orbPh + k * 0.137))), ang = (pn + 1) * PI / 4;
                const float tl = (float)(a * std::cos(ang)), tr = (float)(a * std::sin(ang)); dgl[k] = (tl - gl[k]) / 32; dgr[k] = (tr - gr[k]) / 32;
            }
            for (int k = K; k < Partials::K; k++) { dgl[k] = -gl[k] / 32; dgr[k] = -gr[k] / 32; }
        }
        fmPh += f * fmRatio / sr; const double fm = fmAmt > 0 ? fmAmt * fsin(fmPh) : 0;
        double yl = 0, yr = 0; const float* T = sineTab().data();
        for (int k = 0; k < Partials::K; k++) {
            if (k >= K) { if (gl[k] == 0 && gr[k] == 0) continue; if (std::abs(gl[k]) < 1e-5f && std::abs(gr[k]) < 1e-5f) { gl[k] = gr[k] = dgl[k] = dgr[k] = 0; continue; } }
            gl[k] += dgl[k]; gr[k] += dgr[k];
            double& p = ph[k]; p += inc[k] * (1 + fm * fmw[k]); if (p >= 1 || p < 0) p -= std::floor(p);
            if (gl[k] == 0 && gr[k] == 0) continue;
            const double x = p * 4096; const int i = (int)x; const double s = T[i] + (T[i + 1] - T[i]) * (x - i);
            yl += s * gl[k]; yr += s * gr[k];
        }
        l = yl * 1.4; r = yr * 1.4;
    }
};

// --- image: Image synth ----------------------------------------------------------------------------------------------------
// Two oscillators play pictures (128 x 64, dropped in, loaded or drawn) and a third is an ordinary wave. Each picture
// oscillator reads its image one of three ways: as a wavetable (each row is one cycle of a wave; Scan moves down the
// rows), as a spectrum (each column is a moment, each row a harmonic's loudness; Scan moves along the columns), or as raw
// data (the pixels straight out as samples: harsh). The third wave can frequency-modulate both; A x B ring modulation,
// drive and bit crushing push it further, then a filter.
class ImageVoice : public EngineVoice {
    std::shared_ptr<const Image> A, B; std::string keyA, keyB; int tries = 0; double mulB = 1, mulC = 0.5; int modeA = 0, modeB = 1, waveC = 0; double scanA = 0, scanB = 0, speedA = 0.2, speedB = 0.1, lvlA = 0.7, lvlB = 0.4, lvlC = 0.2, pitchB = 0, pitchC = 0, fm = 0, ring = 0, drive = 0.3, crush = 0, cut = 9000, res = 0.2, fenv = 0.2;
    double phA = 0, phB = 0, phC = 0, posA = 0, posB = 0, rawA = 0, rawB = 0; Svf fl, fr; DcBlock dl; Rng rng{ 0x1A9E };
    double play(const Image& im, int mode, double& ph, double& raw, double hz, double scan, double sr, double pm) {
        if (mode == 2) {   // raw data: the pixels in reading order, at a rate that follows the note
            raw += hz * 128 / sr; const size_t n = im.px.size(); const size_t i = (size_t)(raw + scan * n) % n; return im.px[i] * 2 - 1;
        }
        ph += hz / sr; ph -= std::floor(ph);
        if (mode == 0) {   // wavetable: rows are cycles
            const double row = scan * (Image::H - 1); const int r0 = (int)row, r1 = std::min(Image::H - 1, r0 + 1); const double rf = row - r0;
            double x = (ph + pm) * Image::W; x -= std::floor(x / Image::W) * Image::W; const int c0 = (int)x % Image::W, c1 = (c0 + 1) % Image::W; const double cf = x - std::floor(x);
            auto at = [&](int rr, int cc) { return im.px[(size_t)rr * Image::W + cc]; };
            const double a = at(r0, c0) + (at(r0, c1) - at(r0, c0)) * cf, b = at(r1, c0) + (at(r1, c1) - at(r1, c0)) * cf; return (a + (b - a) * rf) * 2 - 1;
        }
        // spectrum: column = moment, row = harmonic (top row the highest)
        // sin(n x) for every harmonic n from one sine and cosine: sin((n+1)x) = 2 cos(x) sin(n x) - sin((n-1)x)
        const int col = juce::jlimit(0, Image::W - 1, (int)(scan * (Image::W - 1))); double y = 0, norm = 0;
        const int top = std::min(Image::H, (int)(sr * 0.45 / std::max(1.0, hz))); const double x = 2 * PI * (ph + pm), c2 = 2 * std::cos(x); double sPrev = 0, sCur = std::sin(x);
        for (int h = 0; h < top; h++) { const double a = im.px[(size_t)(Image::H - 1 - h) * Image::W + col]; if (a >= 0.02) { y += a * sCur; norm += a; } const double sN = c2 * sCur - sPrev; sPrev = sCur; sCur = sN; }
        return norm > 0 ? y / std::sqrt(norm * 4 + 1) : 0;
    }
public:
    ImageVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o) : EngineVoice(p, n, vel, t, dur, o) {
        params(p);
    }
protected:
    void params(const FxSlot& p) override {   // a redrawn picture takes over as soon as it is ready
        const auto ka = imgKey(p.str("imgA", ""), 0), kb = imgKey(p.str("imgB", ""), 1);
        if (ka != keyA || !A) { keyA = ka; if (auto x = lookup(store().images, keyA)) A = x; } if (kb != keyB || !B) { keyB = kb; if (auto x = lookup(store().images, keyB)) B = x; }
        modeA = pickOpt(p, "modeA", { "wavetable", "spectrum", "raw" }); modeB = pickOpt(p, "modeB", { "spectrum", "wavetable", "raw" }); modeB = modeB == 0 ? 1 : modeB == 1 ? 0 : 2;
        waveC = pickOpt(p, "waveC", { "sine", "saw", "square", "noise" });
        scanA = p.num("scanA", 0); scanB = p.num("scanB", 0); speedA = p.num("speedA", 0.2); speedB = p.num("speedB", 0.1); lvlA = p.num("lvlA", 0.7); lvlB = p.num("lvlB", 0.4); lvlC = p.num("lvlC", 0.2);
        pitchB = p.num("pitchB", 0); pitchC = p.num("pitchC", -12); fm = p.num("fm", 0); ring = p.num("ring", 0); drive = p.num("drive", 0.3); crush = p.num("crush", 0); cut = p.num("cut", 9000); res = p.num("res", 0.2);        fenv = p.num("fenv", 0.2);
        mulB = std::exp2(pitchB / 12); mulC = std::exp2(pitchC / 12);
    }
    void tick(double f, double e, double age, double sr, double& l, double& r) override {
        if (!A || !B) {   // the pictures were busy being stored (a drawing stroke): look again every few milliseconds
            if (++tries % 128 == 1) { if (!A) A = lookup(store().images, keyA); if (!B) B = lookup(store().images, keyB); }
            if (!A || !B) { l = r = 0; return; }
        }
        (void)age; posA += speedA / sr; posB += speedB / sr;
        auto wrap = [](double v) { v -= std::floor(v); return v; };
        auto tri = [&](double v) { v = wrap(v); return v < 0.5 ? v * 2 : 2 - v * 2; };   // scanning goes there and back
        phC += f * mulC / sr; phC -= std::floor(phC);
        const double c = waveC == 0 ? fsin(phC) : waveC == 1 ? 2 * phC - 1 : waveC == 2 ? (phC < 0.5 ? 1 : -1) : rng.bi();
        const double pm = fm * c * 0.5;
        const double a = play(*A, modeA, phA, rawA, f, tri(scanA + posA), sr, pm), b = play(*B, modeB, phB, rawB, f * mulB, tri(scanB + posB), sr, pm);
        double y = a * lvlA + b * lvlB + c * lvlC; if (ring > 0) y = y * (1 - ring) + a * b * ring * 2;
        if (drive > 0) y = std::tanh(y * (1 + drive * 9)) / std::tanh(1 + drive * 9) * (1 + drive);
        if (crush > 0) { const double st = std::pow(2.0, 12 - crush * 10); y = std::round(y * st) / st; }
        y = dl.tick(y); const double fc = cut * std::exp2(fenv * 4 * e);
        l = fl.lowpass(y, fc, res, sr) * 0.7; r = fr.lowpass(y, fc * 1.02, res, sr) * 0.7;
    }
};

}   // namespace

void prepareEngineData(const Project& p, const SampleBank& bank) {
    std::set<std::string> usedImg;
    for (auto& ch : p.channels) {
        if (ch.type != "engine") continue;
        if (ch.inst.type == "partials") { const auto id = ch.inst.str("sample", ""); if (id.empty()) continue;
            { std::lock_guard<std::mutex> lk(store().mu); if (store().partials.count(id)) continue; }
            if (auto s = bank.get(id)) { auto an = analysePartials(*s); std::lock_guard<std::mutex> lk(store().mu); store().partials[id] = an; } }
        if (ch.inst.type == "image") for (int w = 0; w < 2; w++) { const auto b64 = ch.inst.str(w ? "imgB" : "imgA", ""); const auto key = imgKey(b64, w); usedImg.insert(key);
            { std::lock_guard<std::mutex> lk(store().mu); if (store().images.count(key)) continue; }
            auto im = decodeImage(b64, w); std::lock_guard<std::mutex> lk(store().mu); store().images[key] = im; }
    }
    std::lock_guard<std::mutex> lk(store().mu);   // pictures no channel uses any more (each drawing stroke makes a new one)
    for (auto it = store().images.begin(); it != store().images.end();) it = usedImg.count(it->first) ? std::next(it) : store().images.erase(it);
}

namespace {
// --- goo: Goo drums --------------------------------------------------------------------------------------------------------
// Up to four drum sounds sit in the corners of a small square of fluid (a 20 x 20 grid, stable-fluids simulation), each as
// a cloud of dye. A hit stirs the fluid at the Stir point (a swirl, as hard as the hit); the dyes flow, fold and blend, and
// what you hear is the mix of dyes passing the Listen point, changing through the hit, so one hit can start as a kick and
// smear into a snare. Thick fluid (Viscosity) moves lazily, thin fluid splashes; the flow's speed at the listening point
// can bend the pitch (Wobble) and open a filter (Goo). With Keep stirring, the fluid is not reset between hits.
struct Fluid {
    static constexpr int N = 20, S = (N + 2) * (N + 2);
    float u[S] = {}, v[S] = {}, u0[S] = {}, v0[S] = {}, d[4][S] = {}, d0[S] = {}, p[S] = {}, dv[S] = {}; bool init = false;
    static int IX(int i, int j) { return i + (N + 2) * j; }
    void reset() {
        std::fill(std::begin(u), std::end(u), 0.f); std::fill(std::begin(v), std::end(v), 0.f);
        for (int k = 0; k < 4; k++) for (int j = 1; j <= N; j++) for (int i = 1; i <= N; i++) {
            const double cx = (k & 1) ? 0.78 : 0.22, cy = (k & 2) ? 0.78 : 0.22, x = (i - 0.5) / N, y = (j - 0.5) / N;
            d[k][IX(i, j)] = (float)std::max(0.0, 1 - std::hypot(x - cx, y - cy) / 0.3); }
        init = true;
    }
    static void bnd(int b, float* x) {
        for (int i = 1; i <= N; i++) { x[IX(0, i)] = b == 1 ? -x[IX(1, i)] : x[IX(1, i)]; x[IX(N + 1, i)] = b == 1 ? -x[IX(N, i)] : x[IX(N, i)]; x[IX(i, 0)] = b == 2 ? -x[IX(i, 1)] : x[IX(i, 1)]; x[IX(i, N + 1)] = b == 2 ? -x[IX(i, N)] : x[IX(i, N)]; }
        x[IX(0, 0)] = 0.5f * (x[IX(1, 0)] + x[IX(0, 1)]); x[IX(0, N + 1)] = 0.5f * (x[IX(1, N + 1)] + x[IX(0, N)]); x[IX(N + 1, 0)] = 0.5f * (x[IX(N, 0)] + x[IX(N + 1, 1)]); x[IX(N + 1, N + 1)] = 0.5f * (x[IX(N, N + 1)] + x[IX(N + 1, N)]);
    }
    static void advect(int b, float* dst, const float* src, const float* uu, const float* vv, float dt) {
        const float dt0 = dt * N;
        for (int j = 1; j <= N; j++) for (int i = 1; i <= N; i++) {
            float x = i - dt0 * uu[IX(i, j)], y = j - dt0 * vv[IX(i, j)]; x = juce::jlimit(0.5f, N + 0.5f, x); y = juce::jlimit(0.5f, N + 0.5f, y);
            const int i0 = (int)x, j0 = (int)y; const float s1 = x - i0, s0 = 1 - s1, t1 = y - j0, t0 = 1 - t1;
            dst[IX(i, j)] = s0 * (t0 * src[IX(i0, j0)] + t1 * src[IX(i0, j0 + 1)]) + s1 * (t0 * src[IX(i0 + 1, j0)] + t1 * src[IX(i0 + 1, j0 + 1)]);
        }
        bnd(b, dst);
    }
    void project() {
        const float h = 1.f / N;
        for (int j = 1; j <= N; j++) for (int i = 1; i <= N; i++) { dv[IX(i, j)] = -0.5f * h * (u[IX(i + 1, j)] - u[IX(i - 1, j)] + v[IX(i, j + 1)] - v[IX(i, j - 1)]); p[IX(i, j)] = 0; }
        bnd(0, dv); bnd(0, p);
        for (int it = 0; it < 10; it++) { for (int j = 1; j <= N; j++) for (int i = 1; i <= N; i++) p[IX(i, j)] = (dv[IX(i, j)] + p[IX(i - 1, j)] + p[IX(i + 1, j)] + p[IX(i, j - 1)] + p[IX(i, j + 1)]) / 4; bnd(0, p); }
        for (int j = 1; j <= N; j++) for (int i = 1; i <= N; i++) { u[IX(i, j)] -= 0.5f * (p[IX(i + 1, j)] - p[IX(i - 1, j)]) / h; v[IX(i, j)] -= 0.5f * (p[IX(i, j + 1)] - p[IX(i, j - 1)]) / h; }
        bnd(1, u); bnd(2, v);
    }
    void stir(double sx, double sy, double strength) {   // a swirl around (sx, sy), 0..1
        for (int j = 1; j <= N; j++) for (int i = 1; i <= N; i++) {
            const double x = (i - 0.5) / N - sx, y = (j - 0.5) / N - sy, r = std::hypot(x, y) + 1e-3, fall = std::exp(-r * r / 0.03);
            u[IX(i, j)] += (float)(-y / r * fall * strength); v[IX(i, j)] += (float)(x / r * fall * strength); }
    }
    void step(float dt, float visc) {
        const float keep = std::exp(-dt * (0.3f + visc * 12));
        for (int k = 0; k < S; k++) { u[k] *= keep; v[k] *= keep; }
        std::copy(std::begin(u), std::end(u), u0); std::copy(std::begin(v), std::end(v), v0);
        advect(1, u, u0, u0, v0, dt); advect(2, v, v0, u0, v0, dt); project();
        for (int c = 0; c < 4; c++) { std::copy(std::begin(d[c]), std::end(d[c]), d0); advect(0, d[c], d0, u, v, dt); }
    }
    float at(const float* f, double x, double y) const {   // bilinear, x and y 0..1
        const double gx = juce::jlimit(0.5, N + 0.5, x * N + 0.5), gy = juce::jlimit(0.5, N + 0.5, y * N + 0.5); const int i = (int)gx, j = (int)gy; const double a = gx - i, b = gy - j;
        return (float)((1 - a) * ((1 - b) * f[IX(i, j)] + b * f[IX(i, j + 1)]) + a * ((1 - b) * f[IX(i + 1, j)] + b * f[IX(i + 1, j + 1)]));
    }
};
std::map<std::string, Fluid>& keptFluids() { static std::map<std::string, Fluid> m; return m; }   // audio thread only

class GooVoice : public EngineVoice {
    SampleRef smp[4]; double pos[4] = {}, w[4] = {}, wT[4] = {}; Fluid own_; Fluid* fl = &own_;
    double swirl = 0.6, visc = 0.3, sx = 0.5, sy = 0.5, lx = 0.25, ly = 0.25, drift = 0.2, wobble = 0.2, goo = 0.5, tone = 6000, speedNow = 0, rate = 1; int sinceStep = 0, stepN = 128; double drPh = 0; Svf lpL, lpR;
    bool done = false;
public:
    GooVoice(const Channel& C, const SampleBank* bank, int n, double vel, double t, double dur, const NoteOpts& o, double sr) : EngineVoice(C.inst, n, vel, t, dur, o) {
        own = true; const auto& p = C.inst; const char* def[4] = { "808:kick", "808:snare", "808:clap", "808:hat" };
        for (int k = 0; k < 4; k++) { const auto id = p.str(("s" + std::to_string(k + 1)).c_str(), def[k]); if (bank && !id.empty()) smp[k] = bank->get(id); }
        swirl = p.num("swirl", 0.6); sx = p.num("stirx", 0.5); sy = p.num("stiry", 0.5); params(p); rate = std::pow(2.0, (n - 60) / 12.0); stepN = std::max(32, (int)(sr / 375));
        if (p.str("keep", "off") == "on") { fl = &keptFluids()[C.id]; }
        if (!fl->init) fl->reset(); else if (fl == &own_) fl->reset();
        fl->stir(sx, sy, (2 + swirl * 10) * vel);
        drPh = globalRng().next(); blend(sr); for (int k = 0; k < 4; k++) w[k] = wT[k];   // the blend from the first sample on
    }
protected:
    void params(const FxSlot& p) override {   // how the fluid flows and where it is heard (Stir acts on the next hit)
        visc = p.num("visc", 0.3); lx = p.num("listenx", 0.25); ly = p.num("listeny", 0.25); drift = p.num("drift", 0.2); wobble = p.num("wobble", 0.2); goo = p.num("goo", 0.5); tone = p.num("tone", 6000);
    }
    void blend(double sr) {   // the dyes at the listening point (which drifts in a slow circle) set the mix
        drPh += drift * stepN / sr * 0.7; const double px = juce::jlimit(0.02, 0.98, lx + drift * 0.2 * std::cos(2 * PI * drPh)), py = juce::jlimit(0.02, 0.98, ly + drift * 0.2 * std::sin(2 * PI * drPh));
        double sum = 0; for (int k = 0; k < 4; k++) { wT[k] = smp[k] ? std::max(0.f, fl->at(fl->d[k], px, py)) : 0; sum += wT[k]; }
        const double norm = 1 / std::max(0.35, sum); for (double& x : wT) x *= norm;
        const double uu = fl->at(fl->u, px, py), vv = fl->at(fl->v, px, py); speedNow = std::hypot(uu, vv);
    }
    bool finished() const override { return done; }
    void noteOff() override {}   // drums ring out
    void tick(double, double, double age, double sr, double& l, double& r) override {
        if (++sinceStep >= stepN) {   // the fluid moves a step, and the blend follows the dyes at the listening point
            sinceStep = 0; fl->step((float)(stepN / sr), (float)visc); blend(sr);
        }
        double y = 0; bool any = false; const double bendR = rate * (1 + wobble * juce::jlimit(-0.5, 0.5, speedNow * 0.15 - 0.05));
        for (int k = 0; k < 4; k++) {
            if (!smp[k] || smp[k]->ch.empty()) continue; w[k] += (wT[k] - w[k]) * 0.002;
            const auto& d = smp[k]->ch[0]; const size_t i = (size_t)pos[k]; if (i + 1 >= d.size()) continue; any = true;
            const double fr = pos[k] - i; y += (d[i] + (d[i + 1] - d[i]) * fr) * w[k]; pos[k] += bendR * smp[k]->sr / sr;
        }
        if (!any && age > 0.05) done = true;
        const double fc = tone * std::exp2(goo * juce::jlimit(0.0, 4.0, speedNow * 0.8) - goo);
        l = lpL.lowpass(y, fc, 0.25, sr); r = lpR.lowpass(y, fc * 1.07, 0.25, sr);
    }
};

}   // namespace

// Level trims, measured: one held note at the default settings sits near the regular synth's default (about -21 dB RMS,
// -10 dB peak), so a chord of a few notes stays well clear of clipping and every instrument starts at the same loudness.
std::unique_ptr<Voice> makeEngineVoice(const Channel& C, const SampleBank* bank, int note, double vel, double t, double dur, const NoteOpts& o, double sr) {
    (void)bank; (void)sr; const auto& k = C.inst.type; std::unique_ptr<EngineVoice> v; double db = 0;
    if (k == "chaos") { v = std::make_unique<ChaosVoice>(C.inst, note, vel, t, dur, o); db = -4; }
    else if (k == "model") { v = std::make_unique<ResonatorVoice>(C.inst, note, vel, t, dur, o, sr); db = -8.5; }
    else if (k == "chip") { v = std::make_unique<ChipVoice>(C.inst, note, vel, t, dur, o, sr); db = -6; }
    else if (k == "partials") { v = std::make_unique<PartialsVoice>(C.inst, note, vel, t, dur, o); db = -9; }
    else if (k == "image") { v = std::make_unique<ImageVoice>(C.inst, note, vel, t, dur, o); db = -9.5; }
    else if (k == "goo") { v = std::make_unique<GooVoice>(C, bank, note, vel, t, dur, o, sr); db = -7; }
    else if (k == "fm") { v = std::make_unique<FmChipVoice>(C.inst, note, vel, t, dur, o, sr); db = -7; }
    if (v) v->trim(dbToGain(db));
    return v;
}

}   // namespace us
