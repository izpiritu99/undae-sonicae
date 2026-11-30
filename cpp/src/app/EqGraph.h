// The graphical editor for the EQ effects (Parametric EQ, EQ): the response curve over a log frequency axis with the
// signal's live spectrum behind it, and a numbered, coloured token per band.
//   left-drag a token     frequency (left / right) and gain (up / down); Shift: fine
//   mouse wheel on it     width (Q) of a peak band; slope of a cut band
//   double-click it       reset that band
//   right-click it        that band's menu: reset, off, slope / width
//   right-click elsewhere reset all bands
// Left and right clicks never do the same thing. The knobs under the graph show the same values.
#pragma once
#include <complex>
#include <juce_dsp/juce_dsp.h>
#include "Doc.h"
#include "Theme.h"
#include "engine/Effects.h"

namespace ui {

class EqGraph : public juce::Component, public juce::SettableTooltipClient, private juce::Timer {
public:
    enum Kind { HighPass, LowShelf, Peak, HighShelf, LowPass };
    struct Band { Kind kind; const char *f, *g, *q, *slope; double fixedF, fixedQ; juce::Colour col; const char* name; };

    std::function<const us::FxSlot*()> slot;                            // the effect's current settings
    std::function<void(const char* key, const juce::var& v)> put;       // change one setting (the engine hears it at once)
    std::function<void()> commit;                                      // a gesture ended: one undo step
    std::function<void(const std::string& key, double v)> moved;        // for automation recording and "last touched"

    EqGraph(std::string fxType, const std::string& slotId) : type(std::move(fxType)) {
        const juce::Colour c[] = { juce::Colour(0xff9d6bff), juce::Colour(0xfff277c6), juce::Colour(0xffff8a5c), juce::Colour(0xffe6d15a), juce::Colour(0xff7bd88f), juce::Colour(0xff45d0c4), juce::Colour(0xff5aa9ff) };
        if (type == "peq") bands = { { HighPass, "hpf", nullptr, nullptr, "hps", 0, 0, c[0], "Low cut" }, { LowShelf, "lsf", "lsg", nullptr, nullptr, 0, 0, c[1], "Low shelf" },
                                     { Peak, "p1f", "p1g", "p1q", nullptr, 0, 0, c[2], "Band 1" }, { Peak, "p2f", "p2g", "p2q", nullptr, 0, 0, c[3], "Band 2" }, { Peak, "p3f", "p3g", "p3q", nullptr, 0, 0, c[4], "Band 3" },
                                     { HighShelf, "hsf", "hsg", nullptr, nullptr, 0, 0, c[5], "High shelf" }, { LowPass, "lpf", nullptr, nullptr, "lps", 0, 0, c[6], "High cut" } };
        else bands = { { LowShelf, nullptr, "low", nullptr, nullptr, 120, 0, c[1], "Low" }, { Peak, "midf", "mid", nullptr, nullptr, 0, 0.9, c[3], "Mid" }, { HighShelf, nullptr, "high", nullptr, nullptr, 6000, 0, c[5], "High" } };
        if (!slotId.empty()) tap = us::MeterTap::forSlot(slotId);
        setTooltip("Drag a band: frequency and gain - wheel: width - double-click: reset - right-click: band menu");
        startTimerHz(30);
    }
    static bool handles(const std::string& t) { return t == "peq" || t == "eq"; }
    int idealHeight() const { return 210; }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat(); g.setColour(BG); g.fillRoundedRectangle(r, 6); g.setColour(LINE); g.drawRoundedRectangle(r.reduced(0.5f), 6, 1);
        plot = r.reduced(8, 6).withTrimmedBottom(12).withTrimmedLeft(18);
        g.setFont(mono(FS * 0.66f, false));
        for (double f : { 20.0, 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0, 20000.0 }) {
            const float x = xOf(f); g.setColour(LINE.withAlpha(0.55f)); g.fillRect(x, plot.getY(), 1.f, plot.getHeight());
            g.setColour(DIM); g.drawText(f >= 1000 ? juce::String((int)(f / 1000)) + "k" : juce::String((int)f), (int)x - 14, (int)plot.getBottom() + 1, 28, 11, juce::Justification::centred);
        }
        for (int db = -18; db <= 18; db += 6) { const float y = yOf(db); g.setColour(db == 0 ? LINE.brighter(0.25f) : LINE.withAlpha(0.4f)); g.fillRect(plot.getX(), y, plot.getWidth(), 1.f);
            g.setColour(DIM); g.drawText((db > 0 ? "+" : "") + juce::String(db), (int)r.getX() + 2, (int)y - 6, 22, 12, juce::Justification::centredLeft); }
        // the signal after the EQ, faint behind the curve (-96..0 dBFS over the full height)
        if (!shown.empty()) {
            juce::Path sp; const double sr = tap->rate.load(); bool first = true;
            for (int px = 0; px <= (int)plot.getWidth(); px += 2) {
                const double f0 = fOf(plot.getX() + px), f1 = fOf(plot.getX() + px + 2); int b0 = juce::jlimit(1, N / 2 - 1, (int)(f0 / sr * N)), b1 = juce::jlimit(b0 + 1, N / 2, std::max(b0 + 1, (int)(f1 / sr * N)));
                float v = -120; for (int b = b0; b < b1; b++) v = std::max(v, shown[(size_t)b]);
                const float y = plot.getY() + juce::jlimit(0.f, 1.f, -v / 96.f) * plot.getHeight(); if (first) { sp.startNewSubPath(plot.getX() + px, y); first = false; } else sp.lineTo(plot.getX() + px, y);
            }
            juce::Path fill = sp; fill.lineTo(plot.getRight(), plot.getBottom()); fill.lineTo(plot.getX(), plot.getBottom()); fill.closeSubPath();
            g.setColour(TEXT.withAlpha(0.07f)); g.fillPath(fill); g.setColour(TEXT.withAlpha(0.22f)); g.strokePath(sp, juce::PathStrokeType(1.f));
        }
        auto* s = slot ? slot() : nullptr; if (!s) return;
        // the selected band's own shape, then the whole response, filled to the 0 dB line
        if (sel >= 0) { juce::Path bp; for (int px = 0; px <= (int)plot.getWidth(); px += 2) { const float x = plot.getX() + px, y = yOf(bandDb(*s, bands[(size_t)sel], fOf(x))); if (px == 0) bp.startNewSubPath(x, y); else bp.lineTo(x, y); }
            juce::Path bf = bp; bf.lineTo(plot.getRight(), yOf(0)); bf.lineTo(plot.getX(), yOf(0)); bf.closeSubPath(); g.setColour(bands[(size_t)sel].col.withAlpha(0.16f)); g.fillPath(bf); }
        juce::Path cp; for (int px = 0; px <= (int)plot.getWidth(); px += 2) { const float x = plot.getX() + px, y = yOf(totalDb(*s, fOf(x))); if (px == 0) cp.startNewSubPath(x, y); else cp.lineTo(x, y); }
        juce::Path cf = cp; cf.lineTo(plot.getRight(), yOf(0)); cf.lineTo(plot.getX(), yOf(0)); cf.closeSubPath();
        g.setColour(ACCENT.withAlpha(0.13f)); g.fillPath(cf); g.setColour(juce::Colours::white.withAlpha(0.9f)); g.strokePath(cp, juce::PathStrokeType(2.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        // tokens
        for (size_t i = 0; i < bands.size(); i++) {
            const auto p = tokenAt(*s, bands[i]); const bool on = active(*s, bands[i]), hot = (int)i == sel || (int)i == hover; const float rad = hot ? 10.5f : 9.f;
            if ((int)i == sel) { g.setColour(bands[i].col.withAlpha(0.6f)); g.fillRect(p.x - 0.5f, plot.getY(), 1.f, plot.getHeight()); }
            g.setColour(BG.withAlpha(0.85f)); g.fillEllipse(p.x - rad, p.y - rad, rad * 2, rad * 2);
            g.setColour(bands[i].col.withAlpha(on ? 1.f : 0.45f)); if (on) g.fillEllipse(p.x - rad + 2, p.y - rad + 2, rad * 2 - 4, rad * 2 - 4); g.drawEllipse(p.x - rad, p.y - rad, rad * 2, rad * 2, 2);
            g.setColour(on ? BG : bands[i].col); g.setFont(fontB(FS * 0.74f)); g.drawText(juce::String((int)i + 1), juce::Rectangle<float>(p.x - rad, p.y - rad, rad * 2, rad * 2), juce::Justification::centred);
        }
        // readout of the band under the mouse (or being dragged)
        const int show = drag >= 0 ? drag : hover >= 0 ? hover : sel;
        if (show >= 0) { const auto& b = bands[(size_t)show]; g.setColour(b.col); g.setFont(fontB(FS * 0.78f)); g.drawText(juce::String(show + 1) + u8(" · ") + b.name + u8(" · ") + describe(*s, b), plot.toNearestInt().reduced(6, 3).removeFromTop(16), juce::Justification::topRight); }
    }

    void mouseMove(const juce::MouseEvent& e) override { const int h = hit(e.position); if (h != hover) { hover = h; repaint(); } }
    void mouseExit(const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown(const juce::MouseEvent& e) override {
        auto* s = slot ? slot() : nullptr; if (!s) return; const int h = hit(e.position);
        if (e.mods.isPopupMenu()) { if (h >= 0) { sel = h; bandMenu(h); } else allMenu(); repaint(); return; }
        sel = h; drag = h; repaint(); if (h < 0) return;
        startF = freqOf(*s, bands[(size_t)h]); startG = bands[(size_t)h].g ? s->num(bands[(size_t)h].g, 0) : 0; startPos = e.position;
        const auto& b = bands[(size_t)h]; if (b.slope && slopeOf(*s, b) == 0) set(b.slope, juce::String("12 dB/oct"));   // dragging a cut that is off turns it on
    }
    void mouseDrag(const juce::MouseEvent& e) override {
        auto* s = slot ? slot() : nullptr; if (drag < 0 || !s) return; const auto& b = bands[(size_t)drag]; const double k = e.mods.isShiftDown() ? 0.25 : 1;
        if (b.f) { const double oct = (e.position.x - startPos.x) / plot.getWidth() * std::log2(1000.0) * k; set(b.f, juce::jlimit(lo(b.f), hi(b.f), startF * std::pow(2.0, oct))); }
        if (b.g) { const double dg = -(e.position.y - startPos.y) / plot.getHeight() * 2 * RANGE * k; set(b.g, juce::jlimit(-18.0, 18.0, std::round((startG + dg) * 10) / 10)); }
        repaint();
    }
    void mouseUp(const juce::MouseEvent& e) override { if (drag >= 0 && !e.mods.isPopupMenu() && commit) commit(); drag = -1; repaint(); }
    void mouseDoubleClick(const juce::MouseEvent& e) override { const int h = hit(e.position); if (h >= 0 && !e.mods.isPopupMenu()) { resetBand(h); if (commit) commit(); } }
    void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override {
        auto* s = slot ? slot() : nullptr; const int h = hit(e.position) >= 0 ? hit(e.position) : sel; if (!s || h < 0) { juce::Component::mouseWheelMove(e, w); return; }
        const auto& b = bands[(size_t)h]; const float d = w.deltaY != 0 ? w.deltaY : w.deltaX; if (d == 0) return;
        if (b.q) set(b.q, juce::jlimit(lo(b.q), hi(b.q), s->num(b.q, 1) * (d > 0 ? 1.12 : 1 / 1.12)));
        else if (b.slope) { const int sl = juce::jlimit(0, 2, slopeOf(*s, b) + (d > 0 ? 1 : -1)); set(b.slope, juce::String(sl == 0 ? "off" : sl == 1 ? "12 dB/oct" : "24 dB/oct")); }
        sel = h; if (commit) commit(); repaint();
    }

private:
    std::string type; std::vector<Band> bands; std::shared_ptr<us::MeterTap> tap; juce::Rectangle<float> plot;
    int sel = -1, hover = -1, drag = -1; double startF = 1000, startG = 0; juce::Point<float> startPos;
    static constexpr double RANGE = 20;   // dB shown above and below 0
    static constexpr int N = 4096; juce::dsp::FFT fft{ 12 }; std::vector<float> L, R, work, shown;

    void timerCallback() override {
        if (!isShowing()) return;
        if (tap && tap->w.load() > 0) {
            tap->last(N, L, R); work.assign(2 * N, 0.f);
            for (int i = 0; i < N; i++) work[(size_t)i] = 0.5f * (L[(size_t)i] + R[(size_t)i]) * (float)(0.5 - 0.5 * std::cos(2 * us::PI * i / (N - 1)));
            fft.performFrequencyOnlyForwardTransform(work.data(), true); if (shown.size() != N / 2) shown.assign(N / 2, -120.f);
            for (int b = 0; b < N / 2; b++) { const float db = 20 * std::log10(work[(size_t)b] * 4.f / N + 1e-9f); shown[(size_t)b] = std::max(db, shown[(size_t)b] - 1.5f); }
        }
        repaint();
    }
    float xOf(double f) const { return plot.getX() + (float)(std::log(f / 20.0) / std::log(1000.0)) * plot.getWidth(); }
    double fOf(float x) const { return 20.0 * std::pow(1000.0, (x - plot.getX()) / plot.getWidth()); }
    float yOf(double db) const { return plot.getCentreY() - (float)(juce::jlimit(-RANGE, RANGE, db) / RANGE) * plot.getHeight() * 0.5f; }
    const FxParam* param(const char* k) const { if (auto* sp = fxSpec(type)) for (auto& q : sp->params) if (std::string(q.k) == k) return &q; return nullptr; }
    double lo(const char* k) const { auto* q = param(k); return q ? q->lo : 20; }
    double hi(const char* k) const { auto* q = param(k); return q ? q->hi : 20000; }
    double def(const char* k) const { auto* q = param(k); return q ? q->def : 0; }
    static int slopeOf(const us::FxSlot& s, const Band& b) { const auto v = s.str(b.slope, "off"); return v == "12 dB/oct" ? 1 : v == "24 dB/oct" ? 2 : 0; }
    double freqOf(const us::FxSlot& s, const Band& b) const { return b.f ? s.num(b.f, def(b.f)) : b.fixedF; }
    bool active(const us::FxSlot& s, const Band& b) const { return b.slope ? slopeOf(s, b) > 0 : std::abs(s.num(b.g, 0)) > 0.05; }
    juce::Point<float> tokenAt(const us::FxSlot& s, const Band& b) const {
        const double f = freqOf(s, b); return { xOf(f), b.g ? yOf(s.num(b.g, 0)) : yOf(active(s, b) ? -3 : 0) };
    }
    int hit(juce::Point<float> p) const {
        auto* s = slot ? slot() : nullptr; if (!s) return -1; int best = -1; float bd = 13;
        for (size_t i = 0; i < bands.size(); i++) { const float d = tokenAt(*s, bands[i]).getDistanceFrom(p); if (d < bd) { bd = d; best = (int)i; } }
        return best;
    }
    // the magnitude of one band at f, as the engine's biquads have it (RBJ cookbook; cuts are Butterworth of order 2 / 4)
    double bandDb(const us::FxSlot& s, const Band& b, double f) const {
        const double f0 = freqOf(s, b);
        if (b.kind == HighPass || b.kind == LowPass) { const int sl = slopeOf(s, b); if (!sl) return 0; const double r = b.kind == HighPass ? f0 / f : f / f0; return -10 * std::log10(1 + std::pow(r, 4.0 * sl)); }
        const double gain = s.num(b.g, 0); if (std::abs(gain) < 1e-6) return 0;
        const double sr = 96000, w0 = juce::MathConstants<double>::twoPi * juce::jlimit(10.0, 40000.0, f0) / sr, cw = std::cos(w0), sw = std::sin(w0), A = std::pow(10.0, gain / 40);
        double b0, b1, b2, a0, a1, a2;
        if (b.kind == Peak) { const double q = b.q ? s.num(b.q, 1) : b.fixedQ, al = sw / (2 * std::max(0.05, q)); b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; }
        else { const double al = sw / 2 * std::sqrt(2.0), sq = 2 * std::sqrt(A) * al;
            if (b.kind == LowShelf) { b0 = A * ((A + 1) - (A - 1) * cw + sq); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sq); a0 = (A + 1) + (A - 1) * cw + sq; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sq; }
            else { b0 = A * ((A + 1) + (A - 1) * cw + sq); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sq); a0 = (A + 1) - (A - 1) * cw + sq; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sq; } }
        const std::complex<double> z = std::polar(1.0, -juce::MathConstants<double>::twoPi * f / sr), z2 = z * z;
        return 20 * std::log10(std::max(1e-6, std::abs((b0 + b1 * z + b2 * z2) / (a0 + a1 * z + a2 * z2))));
    }
    double totalDb(const us::FxSlot& s, double f) const { double d = 0; for (auto& b : bands) d += bandDb(s, b, f); if (type == "peq") d += s.num("out", 0); return d; }
    static juce::String hz(double f) { return f >= 1000 ? juce::String(f / 1000, f >= 10000 ? 1 : 2) + " kHz" : juce::String(juce::roundToInt(f)) + " Hz"; }
    juce::String describe(const us::FxSlot& s, const Band& b) const {
        juce::String t = hz(freqOf(s, b));
        if (b.slope) t << u8(" · ") << (slopeOf(s, b) == 0 ? juce::String("off") : s.str(b.slope, "off"));
        if (b.g) { const double gn = s.num(b.g, 0); t << u8(" · ") << (gn > 0 ? "+" : "") << juce::String(gn, 1) << " dB"; }
        if (b.q) t << u8(" · Q ") << juce::String(s.num(b.q, 1), 2);
        return t;
    }
    void set(const char* k, const juce::var& v) { if (put) put(k, v); if (moved && !v.isString()) moved(k, (double)v); }
    void resetBand(int i) {
        const auto& b = bands[(size_t)i];
        if (b.f) set(b.f, def(b.f)); if (b.g) set(b.g, 0.0); if (b.q) set(b.q, def(b.q)); if (b.slope) set(b.slope, juce::String("off"));
        repaint();
    }
    void bandMenu(int i) {
        auto* s = slot ? slot() : nullptr; if (!s) return; const auto& b = bands[(size_t)i];
        Menu m; m.head(juce::String(i + 1) + u8(" · ") + b.name + u8(" · ") + describe(*s, b));
        m.item("Reset this band", [this, i] { resetBand(i); if (commit) commit(); }, true, false, "double-click");
        if (b.g) m.item("Flat (0 dB)", [this, i] { set(bands[(size_t)i].g, 0.0); if (commit) commit(); }, std::abs(s->num(b.g, 0)) > 0.05);
        if (b.slope) { const int sl = slopeOf(*s, b); const char* names[] = { "off", "12 dB/oct", "24 dB/oct" }; const char* labels[] = { "Off", "12 dB per octave", "24 dB per octave" };
            for (int k = 0; k < 3; k++) m.item(labels[k], [this, i, n = names[k]] { set(bands[(size_t)i].slope, juce::String(n)); if (commit) commit(); }, true, sl == k); }
        if (b.q) { m.sep(); const std::pair<const char*, double> w[] = { { "Narrow (Q 4)", 4 }, { "Medium (Q 1)", 1 }, { "Wide (Q 0.5)", 0.5 } };
            for (auto& [nm, q] : w) m.item(nm, [this, i, q = q] { set(bands[(size_t)i].q, q); if (commit) commit(); }, true, std::abs(s->num(b.q, 1) - q) < 0.01); }
        m.show(atMouse());
    }
    void allMenu() {
        Menu m; m.head("EQ"); m.item("Reset all bands", [this] { for (size_t i = 0; i < bands.size(); i++) resetBand((int)i); if (commit) commit(); });
        m.show(atMouse());
    }
};

}   // namespace ui
