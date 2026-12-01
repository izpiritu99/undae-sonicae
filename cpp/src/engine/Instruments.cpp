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
    void kill(double t) override { relAt = std::min(relAt, t); env.r = 0.01; released = true; }
    void slide(int to, double t, double d) override { bend.glide(bendBase + (to - note) * 100.0, t, d); }
    void setBend(double cents) override { bend.v = cents; bend.ts = -1; }
    void render(float* L, float* R, float*, int n, double t, double sr) override {
        const double dt = 1 / sr;
        for (int i = 0; i < n; i++, t += dt) {
            if (t < t0) continue; if (t >= end) break;
            if (t >= relAt && env.stage < 2) env.release();
            const double e = env.tick(dt); if (env.stage == 3) { end = t; break; }
            const double f = mtof(note) * std::exp2(bend.at(t) / 1200);
            double l = 0, r = 0; tick(f, e, t - t0, sr, l, r);
            float yl = (float)(l * e * gain), yr = (float)(r * e * gain); if (pan != 0) panStereo(yl, yr, pan);   // a per-note pan
            L[i] += yl; R[i] += yr;
        }
    }
protected:
    virtual void tick(double f, double env, double age, double sr, double& l, double& r) = 0;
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

}   // namespace

std::unique_ptr<Voice> makeEngineVoice(const Channel& C, const SampleBank* bank, int note, double vel, double t, double dur, const NoteOpts& o, double sr) {
    (void)bank; (void)sr; const auto& k = C.inst.type;
    if (k == "chaos") return std::make_unique<ChaosVoice>(C.inst, note, vel, t, dur, o);
    return nullptr;
}

}   // namespace us
