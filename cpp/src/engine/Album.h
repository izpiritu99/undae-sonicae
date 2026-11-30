// Mastering an album: render each song from its saved project file (so the latest version is always used), run the
// album's mastering chain, bring each to a loudness target (integrated LUFS, ITU-R BS.1770 K-weighting and gating), hold
// the peaks under a ceiling with a look-ahead limiter, and write numbered, tagged files plus one continuous album file.
// Header-only: used by the Mastering view.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include "Effects.h"
#include "Engine.h"
#include "Samples.h"
#include "Writer.h"

namespace us {

struct AlbumTrack { std::string file, title; double gainDb = 0, gapSec = 2; };
struct Album {
    std::string title = "Untitled album", artist; double lufs = -14, ceilingDb = -1; bool matchEach = true; std::string format = "wav24";
    std::vector<AlbumTrack> tracks; std::vector<FxSlot> chain;
};

inline juce::var albumToVar(const Album& a) {
    auto* o = new juce::DynamicObject(); o->setProperty("title", juce::String(a.title)); o->setProperty("artist", juce::String(a.artist)); o->setProperty("lufs", a.lufs); o->setProperty("ceiling", a.ceilingDb);
    o->setProperty("matchEach", a.matchEach); o->setProperty("format", juce::String(a.format));
    juce::Array<juce::var> ts; for (auto& t : a.tracks) { auto* to = new juce::DynamicObject(); to->setProperty("file", juce::String(t.file)); to->setProperty("title", juce::String(t.title)); to->setProperty("gain", t.gainDb); to->setProperty("gap", t.gapSec); ts.add(juce::var(to)); }
    o->setProperty("tracks", ts);
    juce::Array<juce::var> ch; for (auto& f : a.chain) { auto* fo = new juce::DynamicObject(); fo->setProperty("id", juce::String(f.id)); fo->setProperty("type", juce::String(f.type)); fo->setProperty("on", f.on);
        auto* po = new juce::DynamicObject(); for (auto& nv : f.p) po->setProperty(nv.name, nv.value); fo->setProperty("p", juce::var(po)); ch.add(juce::var(fo)); }
    o->setProperty("chain", ch); return juce::var(o);
}
inline Album albumFromVar(const juce::var& v) {
    Album a; if (!v.isObject()) return a;
    a.title = v.getProperty("title", "Untitled album").toString().toStdString(); a.artist = v.getProperty("artist", "").toString().toStdString();
    a.lufs = (double)v.getProperty("lufs", -14.0); a.ceilingDb = (double)v.getProperty("ceiling", -1.0); a.matchEach = (bool)v.getProperty("matchEach", true); a.format = v.getProperty("format", "wav24").toString().toStdString();
    if (auto* ts = v.getProperty("tracks", juce::var()).getArray()) for (auto& t : *ts) a.tracks.push_back({ t.getProperty("file", "").toString().toStdString(), t.getProperty("title", "").toString().toStdString(), (double)t.getProperty("gain", 0.0), (double)t.getProperty("gap", 2.0) });
    if (auto* ch = v.getProperty("chain", juce::var()).getArray()) for (auto& f : *ch) { FxSlot s; s.id = f.getProperty("id", juce::String(newId())).toString().toStdString(); s.type = f.getProperty("type", "").toString().toStdString(); s.on = (bool)f.getProperty("on", true);
        if (auto* po = f.getProperty("p", juce::var()).getDynamicObject()) s.p = po->getProperties(); if (!s.type.empty()) a.chain.push_back(s); }
    return a;
}

// a project file rendered like an export: the song (or, with none, its first pattern four times)
inline juce::AudioBuffer<float> renderProjectFile(const juce::File& f, double rate) {
    auto proj = std::make_shared<Project>(loadProject(f)); auto bank = std::make_shared<SampleBank>(); bank->addFromProject(*proj);
    Engine eng(bank); eng.prepare(rate, 512); eng.setProject(proj);
    Mode mode = Mode::Song; std::string pid; int loops = 1;
    if (proj->songBars() == 0) { mode = Mode::Pattern; loops = 4; if (!proj->patterns.empty()) pid = proj->patterns[0].id; }
    return eng.render(mode, pid, loops, rate);
}

inline void applyChain(juce::AudioBuffer<float>& b, const std::vector<FxSlot>& chain, double rate) {
    if (b.getNumChannels() < 2) return;
    for (auto& f : chain) {
        if (!f.on || f.type == "plugin") continue; auto e = makeEffect(f.type); if (!e) continue; e->prepare(rate, 512); e->set(f); e->offlineReady();
        float* L = b.getWritePointer(0); float* R = b.getWritePointer(1);
        for (int o = 0; o < b.getNumSamples(); o += 512) e->process(L + o, R + o, std::min(512, b.getNumSamples() - o));
    }
}

// integrated loudness in LUFS (BS.1770: K-weighting, 400 ms blocks with 75 % overlap, -70 LUFS absolute and -10 LU
// relative gates)
inline double integratedLufs(const juce::AudioBuffer<float>& b, double rate) {
    if (b.getNumSamples() < (int)(0.4 * rate) || b.getNumChannels() < 2) return -200;
    Biquad shL, shR, hpL, hpR; for (auto* q : { &shL, &shR }) { q->type = FilterType::Highshelf; q->set(rate, 1681.97, 0.7072, 4.0); } for (auto* q : { &hpL, &hpR }) { q->type = FilterType::Highpass; q->set(rate, 38.13, 0.5003, 0); }
    const int n = b.getNumSamples(); std::vector<double> e((size_t)n);
    const float* L = b.getReadPointer(0); const float* R = b.getReadPointer(1);
    for (int i = 0; i < n; i++) { const double l = hpL.tick(shL.tick(L[i])), r = hpR.tick(shR.tick(R[i])); e[(size_t)i] = l * l + r * r; }
    const int blk = (int)(0.4 * rate), hop = blk / 4; std::vector<double> z;
    double run = 0; for (int i = 0; i < blk; i++) run += e[(size_t)i];
    for (int s = 0; s + blk <= n; s += hop) { if (s > 0) for (int i = 0; i < hop; i++) { run -= e[(size_t)(s - hop + i)]; run += e[(size_t)(s + blk - hop + i)]; } z.push_back(run / blk); }
    auto L_of = [](double ms) { return -0.691 + 10 * std::log10(ms + 1e-30); };
    double sum = 0; int cnt = 0; for (double v : z) if (L_of(v) > -70) { sum += v; cnt++; } if (!cnt) return -200;
    const double rel = L_of(sum / cnt) - 10; sum = 0; cnt = 0; for (double v : z) if (L_of(v) > -70 && L_of(v) > rel) { sum += v; cnt++; }
    return cnt ? L_of(sum / cnt) : -200;
}

// look-ahead peak limiter: the gain falls ahead of a peak (1.5 ms) and recovers over `releaseSec`; nothing passes above the ceiling
inline void limitTo(juce::AudioBuffer<float>& b, double rate, double ceilingDb, double releaseSec = 0.08) {
    if (b.getNumChannels() < 2) return; const float ceil = (float)dbToGain(ceilingDb); const int la = std::max(1, (int)(0.0015 * rate)), n = b.getNumSamples();
    float* L = b.getWritePointer(0); float* R = b.getWritePointer(1);
    std::vector<float> need((size_t)n, 1.f); for (int i = 0; i < n; i++) { const float pk = std::max(std::abs(L[i]), std::abs(R[i])); if (pk > ceil) need[(size_t)i] = ceil / pk; }
    std::vector<float> g((size_t)n, 1.f); float cur = 1; const float rel = (float)(1 - std::exp(-1 / (releaseSec * rate)));
    std::deque<std::pair<int, float>> win;   // running minimum of `need` over the next `la` samples
    for (int i = 0; i < n + la; i++) {
        if (i < n) { while (!win.empty() && win.back().second >= need[(size_t)i]) win.pop_back(); win.push_back({ i, need[(size_t)i] }); }
        const int j = i - la; if (j < 0) continue; while (!win.empty() && win.front().first < j) win.pop_front();
        const float target = win.empty() ? 1.f : win.front().second;
        cur = target < cur ? target : cur + (target - cur) * rel; g[(size_t)j] = cur;
    }
    for (int i = 0; i < n; i++) { L[i] = juce::jlimit(-ceil, ceil, L[i] * g[(size_t)i]); R[i] = juce::jlimit(-ceil, ceil, R[i] * g[(size_t)i]); }
}

// render, master and write the whole album into `dir`; progress(0..1, what); returns "" or what went wrong
inline std::string exportAlbum(const Album& a, const juce::File& dir, double rate, std::function<void(double, const juce::String&)> progress) {
    if (a.tracks.empty()) return "The album has no songs";
    dir.createDirectory(); juce::AudioBuffer<float> whole(2, 0); int total = 0; std::vector<juce::AudioBuffer<float>> done;
    const bool flac = a.format == "flac"; const int bits = a.format == "wav16" ? 16 : 24;
    for (size_t k = 0; k < a.tracks.size(); k++) {
        const auto& t = a.tracks[k]; const juce::File f(t.file);
        if (progress) progress((double)k / a.tracks.size(), "Rendering " + juce::String(t.title));
        if (!f.existsAsFile()) return "Song not found: " + t.file;
        juce::AudioBuffer<float> b;
        try { b = renderProjectFile(f, rate); } catch (const std::exception& e) { return t.title + ": " + e.what(); }
        if (b.getNumChannels() < 2) b.setSize(2, b.getNumSamples(), true, true, false);
        b.applyGain((float)dbToGain(t.gainDb)); applyChain(b, a.chain, rate);
        if (a.matchEach) { const double l = integratedLufs(b, rate); if (l > -100) b.applyGain((float)dbToGain(a.lufs - l)); }
        limitTo(b, rate, a.ceilingDb);
        done.push_back(std::move(b));
    }
    if (!a.matchEach) {   // one gain for the whole album, so the songs keep their loudness relative to each other
        juce::AudioBuffer<float> all(2, 0); for (auto& b : done) { const int at = all.getNumSamples(); all.setSize(2, at + b.getNumSamples(), true, false, true); for (int c = 0; c < 2; c++) all.copyFrom(c, at, b, c, 0, b.getNumSamples()); }
        const double l = integratedLufs(all, rate); if (l > -100) for (auto& b : done) { b.applyGain((float)dbToGain(a.lufs - l)); limitTo(b, rate, a.ceilingDb); }
    }
    auto write = [&](const juce::AudioBuffer<float>& b, const juce::File& out, const juce::String& title, int trackNo) -> std::string {
        out.deleteFile(); std::unique_ptr<juce::AudioFormat> fmt; if (flac) fmt = std::make_unique<juce::FlacAudioFormat>(); else fmt = std::make_unique<juce::WavAudioFormat>();
        std::unordered_map<juce::String, juce::String> meta;
        if (!flac) { meta[juce::WavAudioFormat::riffInfoTitle] = title; meta[juce::WavAudioFormat::riffInfoArtist] = juce::String(a.artist); meta[juce::WavAudioFormat::riffInfoProductName] = juce::String(a.title);
                     if (trackNo > 0) meta[juce::WavAudioFormat::riffInfoTrackNumber] = juce::String(trackNo); }
        const auto o = juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(bits).withMetadataValues(meta);
        std::unique_ptr<juce::OutputStream> os = std::make_unique<juce::FileOutputStream>(out); auto w = fmt->createWriterFor(os, o);
        if (!w) return "Cannot write " + out.getFullPathName().toStdString(); w->writeFromAudioSampleBuffer(b, 0, b.getNumSamples()); return {};
    };
    const juce::String ext = flac ? ".flac" : ".wav";
    for (size_t k = 0; k < done.size(); k++) {
        const auto& t = a.tracks[k]; if (progress) progress(0.85 + 0.1 * k / done.size(), "Writing " + juce::String(t.title));
        const auto name = juce::String(k + 1).paddedLeft('0', 2) + " - " + juce::File::createLegalFileName(juce::String(t.title)) + ext;
        if (auto err = write(done[k], dir.getChildFile(name), juce::String(t.title), (int)k + 1); !err.empty()) return err;
        const int gap = k + 1 < done.size() ? (int)(t.gapSec * rate) : 0; const int at = total; total += done[k].getNumSamples() + gap;
        whole.setSize(2, total, true, true, true); for (int c = 0; c < 2; c++) whole.copyFrom(c, at, done[k], c, 0, done[k].getNumSamples());
    }
    if (progress) progress(0.97, "Writing the album file");
    if (auto err = write(whole, dir.getChildFile("00 - " + juce::File::createLegalFileName(juce::String(a.title)) + " (album)" + ext), juce::String(a.title), 0); !err.empty()) return err;
    if (progress) progress(1, "Done");
    return {};
}

}   // namespace us
