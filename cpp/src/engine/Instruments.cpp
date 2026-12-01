#include "Instruments.h"
#include <cmath>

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
        gain = std::pow(clampd(vel, 0, 1), 1.0 + p.num("vel", 0.6)) * p.num("gain", 0.7); bendBase = o.bend; bend.v = o.bend; relAt = dur >= 0 ? t + dur : 1e30; pan = o.pan; velocity = vel;
    }
    bool stereo() const override { return true; }
    void release(double t) override { relAt = std::min(relAt, t); released = true; }
    void kill(double t) override { relAt = std::min(relAt, t); env.r = 0.01; released = true; if (own && killedAt < 0) killedAt = std::max(t, t0); }
    void slide(int to, double t, double d) override { bend.glide(bendBase + (to - note) * 100.0, t, d); }
    void setBend(double cents) override { bend.v = cents; bend.ts = -1; }
    void render(float* L, float* R, float*, int n, double t, double sr) override {
        const double dt = 1 / sr;
        for (int i = 0; i < n; i++, t += dt) {
            if (t < t0) continue; if (t >= end) break;
            double e;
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
            float yl = (float)(l * e * gain), yr = (float)(r * e * gain); if (pan != 0) panStereo(yl, yr, pan);   // a per-note pan
            L[i] += yl; R[i] += yr;
        }
    }
protected:
    virtual void tick(double f, double env, double age, double sr, double& l, double& r) = 0;
    virtual void noteOff() {}                 // own-envelope instruments: the key came up
    virtual bool finished() const { return false; }   // ... and their sound has died away
    bool own = false, keyOff = false; double killedAt = -1;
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
        const auto kinds = { "Rossler spiral", "Lorenz butterfly", "Duffing spring" };
        s1.kind = pickOpt(p, "sys1", kinds); s2.kind = pickOpt(p, "sys2", { "Duffing spring", "Rossler spiral", "Lorenz butterfly" }); s2.kind = s2.kind == 0 ? 2 : s2.kind == 1 ? 0 : 1;
        s1.chaos = p.num("chaos1", 0.5); s2.chaos = p.num("chaos2", 0.3); ratio2 = std::pow(2.0, p.num("ratio2", 7) / 12); mix2 = p.num("mix2", 0.3); am = p.num("am", 0); fm = p.num("fm", 0.2);
        evolve = p.num("evolve", 0.2); width = p.num("width", 0.5); cut = p.num("cut", 6000); res = p.num("res", 0.2); fenv = p.num("fenv", 0.3);
        Rng& r = globalRng(); s1.x = 0.1 + 0.05 * r.bi(); s1.y = 0.05 * r.bi(); s1.z = s1.kind == 1 ? 20 : 0; s2.x = 0.1 + 0.05 * r.bi(); s2.z = s2.kind == 1 ? 20 : 0; evPh = r.next();
        if (s1.kind == 1) { s1.x = 1; s1.y = 1; } if (s2.kind == 1) { s2.x = 1; s2.y = 1; }
    }
protected:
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
    Biquad bodyF[4]; Svf fl; DcBlock dc;
public:
    ResonatorVoice(const FxSlot& p, int n, double vel, double t, double dur, const NoteOpts& o, double sr) : EngineVoice(p, n, vel, t, dur, o) {
        model = pickOpt(p, "model", { "bowed string", "blown pipe", "struck metal" }); pressure = p.num("pressure", 0.5); position = p.num("position", 0.12); damp = p.num("damp", 0.4);
        inharm = p.num("inharm", 0.3); noise = p.num("noise", 0.1); body = p.num("body", 0.4); bsize = p.num("bsize", 0.5); vib = p.num("vib", 0.1); cut = p.num("cut", 8000); res = p.num("res", 0.1); fenv = p.num("fenv", 0);
        neck.init((size_t)(sr / 20) + 8); bridge.init((size_t)(sr / 20) + 8); bore.init((size_t)(sr / 20) + 8);
        const double bf[4] = { 220, 410, 980, 2400 }, bq[4] = { 6, 8, 10, 7 };
        for (int k = 0; k < 4; k++) { bodyF[k].type = FilterType::Bandpass; bodyF[k].set(sr, bf[k] * (0.5 + bsize), bq[k], 0); }
        if (model == 2) {   // modal metal: ratios between a free bar and a bell, stretched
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
        own = true; voice = pickOpt(p, "voice", { "pulse", "wave", "noise" }); duty = pickOpt(p, "duty", { "50 %", "25 %", "12.5 %", "75 %" }); duty = duty == 0 ? 2 : duty == 1 ? 1 : duty == 2 ? 0 : 3;
        vol0 = (int)std::lround(p.num("vol", 15)); envDir = pickOpt(p, "envdir", { "down", "up" }); envStep = (int)std::lround(p.num("envstep", 2));
        sweepPace = (int)std::lround(p.num("sweep", 0)); sweepDir = pickOpt(p, "sweepdir", { "up", "down" }); sweepShift = (int)std::lround(p.num("shift", 2));
        noiseWidth = pickOpt(p, "width", { "15-bit", "7-bit" }) ? 7 : 15; waveSet = pickOpt(p, "wave", { "triangle", "saw", "square", "sine", "organ", "buzz" });
        vol = vol0; capK = std::pow(0.999958, 4194304.0 / sr);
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
        own = true; alg = juce::jlimit(0, 7, (int)std::lround(p.num("alg", 4))); fb = juce::jlimit(0, 7, (int)std::lround(p.num("fb", 5)));
        static const double lfoT[8] = { 3.98, 5.56, 6.02, 6.37, 6.88, 9.63, 48.1, 72.2 }; const int lf = (int)std::lround(p.num("lfo", 0)); lfoHz = lf > 0 ? lfoT[std::min(7, lf - 1)] : 0;
        ams = juce::jlimit(0, 3, (int)std::lround(p.num("ams", 0))); fms = juce::jlimit(0, 7, (int)std::lround(p.num("fms", 0))); ladder = p.str("ladder", "on") == "on"; model1 = p.str("lowpass", "on") == "on";
        for (int k = 0; k < 4; k++) { const std::string s = std::to_string(k + 1); auto& q = op[k];
            auto I = [&](const char* nm, double def) { return (int)std::lround(p.num((nm + s).c_str(), def)); };
            const int defTl[4] = { 30, 20, 25, 0 }; q.mul = I("mul", k == 0 ? 2 : 1); q.dt = I("dt", 0); q.tl = I("tl", defTl[k]); q.ar = I("ar", 31); q.d1r = I("d1r", 8); q.d1l = I("d1l", 3); q.d2r = I("d2r", 2); q.rr = I("rr", 7); q.att = 1023; q.stage = 0; }
    }
protected:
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

}   // namespace

std::unique_ptr<Voice> makeEngineVoice(const Channel& C, const SampleBank* bank, int note, double vel, double t, double dur, const NoteOpts& o, double sr) {
    (void)bank; (void)sr; const auto& k = C.inst.type;
    if (k == "chaos") return std::make_unique<ChaosVoice>(C.inst, note, vel, t, dur, o);
    if (k == "model") return std::make_unique<ResonatorVoice>(C.inst, note, vel, t, dur, o, sr);
    if (k == "chip") return std::make_unique<ChipVoice>(C.inst, note, vel, t, dur, o, sr);
    if (k == "fm") return std::make_unique<FmChipVoice>(C.inst, note, vel, t, dur, o, sr);
    return nullptr;
}

}   // namespace us
