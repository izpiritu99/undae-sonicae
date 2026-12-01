// Growing synth patches: the synth's settings treated as genes. mutate() makes a variation of a patch (small amounts
// nudge levels, times and the filter; large amounts also swap waves and octaves); crossover() mixes two parents gene by
// gene. growTowards() breeds patches towards a recorded sound: each candidate is rendered offline and compared with the
// sound by its spectrum in three stretches of time (onset, body, tail) and its loudness curve; the closest ones are kept,
// mixed and mutated, generation after generation, with smaller steps as it closes in.
#pragma once
#include <atomic>
#include <thread>
#include <juce_dsp/juce_dsp.h>
#include "engine/Analysis.h"
#include "engine/Voices.h"

namespace ui {

struct Gene { double* v; double lo, hi; bool logScale; };
inline std::vector<Gene> genes(us::SynthP& s) {
    std::vector<Gene> g;
    for (auto& o : s.osc) { g.push_back({ &o.level, 0, 1, false }); g.push_back({ &o.fine, -50, 50, false }); g.push_back({ &o.morph, 0, 1, false }); g.push_back({ &o.pan, -1, 1, false }); }
    g.push_back({ &s.detune, 0, 60, false }); g.push_back({ &s.sub, 0, 1, false }); g.push_back({ &s.noise, 0, 1, false }); g.push_back({ &s.noiseTone, 0, 1, false }); g.push_back({ &s.fm, 0, 1, false }); g.push_back({ &s.ring, 0, 1, false });
    for (auto* f : { &s.f1, &s.f2 }) { g.push_back({ &f->cutoff, 40, 18000, true }); g.push_back({ &f->q, 0.3, 18, true }); g.push_back({ &f->env, -1, 1, false }); g.push_back({ &f->drive, 0, 1, false }); }
    for (auto* e : { &s.aenv, &s.fenv, &s.menv }) { g.push_back({ &e->a, 0.001, 3, true }); g.push_back({ &e->d, 0.01, 4, true }); g.push_back({ &e->s, 0, 1, false }); g.push_back({ &e->r, 0.01, 4, true }); }
    g.push_back({ &s.shaperAmt, 0, 1, false });
    return g;
}
inline const std::vector<std::string>& growWaves() { static const std::vector<std::string> w = { "sine", "triangle", "sawtooth", "square", "pulse25", "pulse10", "softsaw", "organ", "bell", "vocal", "metal", "stair" }; return w; }
inline void mutate(us::SynthP& s, double amount, juce::Random& r) {
    for (auto& g : genes(s)) {
        if (r.nextDouble() > 0.35 + amount * 0.4) continue;
        if (g.logScale) *g.v = juce::jlimit(g.lo, g.hi, *g.v * std::exp2((r.nextDouble() * 2 - 1) * amount * 3));
        else *g.v = juce::jlimit(g.lo, g.hi, *g.v + (r.nextDouble() * 2 - 1) * amount * (g.hi - g.lo) * 0.5);
    }
    for (auto& o : s.osc) {
        if (r.nextDouble() < amount * 0.25) o.wave = growWaves()[(size_t)r.nextInt((int)growWaves().size())];
        if (r.nextDouble() < amount * 0.12) o.oct = juce::jlimit(-2.0, 2.0, o.oct + (r.nextBool() ? 1 : -1));
        if (r.nextDouble() < amount * 0.08) o.semi = r.nextBool() ? 7 : (r.nextBool() ? 12 : 0);
        if (r.nextDouble() < amount * 0.1) o.on = !o.on;
    }
    if (!s.osc[0].on && !s.osc[1].on && !s.osc[2].on) s.osc[0].on = true;   // never silent
    if (r.nextDouble() < amount * 0.15) s.f1.type = r.nextBool() ? "lowpass" : (r.nextBool() ? "bandpass" : "highpass");
}
inline us::SynthP crossover(const us::SynthP& a, const us::SynthP& b, juce::Random& r) {
    us::SynthP c = a; us::SynthP bb = b; auto gc = genes(c); auto gb = genes(bb);
    for (size_t i = 0; i < gc.size(); i++) if (r.nextBool()) *gc[i].v = *gb[i].v;
    for (int k = 0; k < 3; k++) if (r.nextBool()) c.osc[k] = b.osc[k];
    return c;
}

// a sound's fingerprint: 24 log-spaced bands (60 Hz - 12 kHz) in dB for the onset, body and tail, and a 16-point loudness curve
struct Print { std::vector<double> bands, env; };
inline Print fingerprint(const std::vector<float>& x, double sr, double len = 0.8) {
    Print p; const int FN = 1024; juce::dsp::FFT fft(10); std::vector<float> win(FN), w(2 * FN);
    for (int i = 0; i < FN; i++) win[(size_t)i] = (float)(0.5 - 0.5 * std::cos(juce::MathConstants<double>::twoPi * i / FN));
    const size_t n = std::min(x.size(), (size_t)(len * sr)); const double seg[4] = { 0, 0.1, 0.4, len };
    for (int s = 0; s < 3; s++) {
        std::vector<double> acc(24, 0.0); int frames = 0;
        for (size_t st = (size_t)(seg[s] * sr); st + FN <= std::max(n, (size_t)FN) && st < (size_t)(seg[s + 1] * sr); st += FN / 2) {
            std::fill(w.begin(), w.end(), 0.f); for (int i = 0; i < FN; i++) w[(size_t)i] = (st + i < x.size() ? x[st + i] : 0.f) * win[(size_t)i];
            fft.performFrequencyOnlyForwardTransform(w.data(), true); frames++;
            for (int b = 0; b < 24; b++) { const double f0 = 60 * std::pow(200.0, b / 24.0), f1 = 60 * std::pow(200.0, (b + 1) / 24.0); double e = 0;
                for (int k = std::max(1, (int)(f0 / sr * FN)); k <= std::min(FN / 2 - 1, (int)(f1 / sr * FN)); k++) e += (double)w[(size_t)k] * w[(size_t)k]; acc[(size_t)b] += e; }
        }
        for (auto& v : acc) p.bands.push_back(10 * std::log10(v / std::max(1, frames) + 1e-9));
    }
    for (int k = 0; k < 16; k++) { double e = 0; const size_t a = (size_t)(k * len / 16 * sr), b = (size_t)((k + 1) * len / 16 * sr); for (size_t i = a; i < b && i < x.size(); i++) e += (double)x[i] * x[i]; p.env.push_back(10 * std::log10(e / std::max<size_t>(1, b - a) + 1e-9)); }
    return p;
}
inline double printDistance(const Print& a, const Print& b) {
    // the spectra compared by shape (each relative to its own average), the loudness curves likewise, plus a little of the level
    auto mean = [](const std::vector<double>& v) { double s = 0; for (double x : v) s += x; return v.empty() ? 0 : s / v.size(); };
    const double ma = mean(a.bands), mb = mean(b.bands), ea = mean(a.env), eb = mean(b.env); double d = 0;
    for (size_t i = 0; i < a.bands.size() && i < b.bands.size(); i++) { const double x = (a.bands[i] - ma) - (b.bands[i] - mb); d += std::min(x * x, 900.0); }
    for (size_t i = 0; i < a.env.size() && i < b.env.size(); i++) { const double x = std::max(-60.0, a.env[i] - ea) - std::max(-60.0, b.env[i] - eb); d += 2 * std::min(x * x, 900.0); }
    return d / 100 + std::abs(ma - mb) * 0.05;
}
inline std::vector<float> renderPatch(const us::SynthP& s, int note, double sr, double len = 0.8, double hold = 0.5) {
    const int N = (int)(len * sr); std::vector<float> L((size_t)N, 0.f), R((size_t)N, 0.f), M((size_t)N, 0.f); us::NoteOpts o;
    auto v = us::makeSynthVoice(s, note, 0.9, 0, hold, o, sr); if (!v) return M;
    for (int off = 0; off < N; off += 256) v->render(L.data() + off, R.data() + off, M.data() + off, std::min(256, N - off), off / sr, sr);
    for (int i = 0; i < N; i++) M[(size_t)i] += 0.5f * (L[(size_t)i] + R[(size_t)i]); return M;
}

// breed towards a sound (run on a background thread); progress 0..1; returns the closest patch and its distance
inline std::pair<us::SynthP, double> growTowards(const us::SynthP& seed, const us::Sample& target, std::function<void(double)> progress, const std::atomic<bool>* stop = nullptr, int gens = 30, int pop = 24) {
    const double sr = 22050; auto mono = us::toMono(target); const double tsr = target.sr;
    const double pitch = us::pitchOf(std::vector<float>(mono.begin(), mono.begin() + (long)std::min(mono.size(), (size_t)(tsr * 1.0))), tsr); const int note = pitch > 0 ? (int)std::lround(pitch) : 48;
    const Print want = fingerprint(mono, tsr); juce::Random r(1234);
    // how long the sound is held: until its level has fallen 30 dB from its peak (a note's hold time for the candidates)
    double hold = 0.5; { float pk = 0; for (float v : mono) pk = std::max(pk, std::abs(v)); for (size_t i = mono.size(); i-- > 0;) if (std::abs(mono[i]) > pk * 0.03f) { hold = juce::jlimit(0.05, 0.7, i / tsr - 0.1); break; } }
    std::vector<std::pair<double, us::SynthP>> popu;
    auto score = [&](const us::SynthP& s) { return printDistance(fingerprint(renderPatch(s, note, sr, 0.8, hold), sr), want); };
    popu.push_back({ score(seed), seed });
    for (int i = 1; i < pop; i++) { us::SynthP s = seed; mutate(s, 0.9, r); popu.push_back({ score(s), s }); }
    for (int g = 0; g < gens; g++) {
        if (stop && stop->load()) break;
        std::sort(popu.begin(), popu.end(), [](auto& a, auto& b) { return a.first < b.first; }); popu.resize(5);
        const double amt = 0.7 * (1 - (double)g / gens) + 0.08;
        while ((int)popu.size() < pop) { const auto& a = popu[(size_t)r.nextInt(5)].second; const auto& b = popu[(size_t)r.nextInt(5)].second; us::SynthP c = r.nextDouble() < 0.6 ? crossover(a, b, r) : a; mutate(c, amt, r); popu.push_back({ score(c), c }); }
        if (progress) progress((g + 1.0) / gens);
    }
    std::sort(popu.begin(), popu.end(), [](auto& a, auto& b) { return a.first < b.first; });
    return { popu[0].second, popu[0].first };
}

}   // namespace ui
