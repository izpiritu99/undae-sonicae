// Modulation: the project's modulators (universal modulation). Each is an LFO (sine, triangle, saw, square, random; free
// in Hz or locked to the song) or an envelope follower (a bus's level), with a depth knob for every target it moves.
// Targets are added from any knob or fader's right-click menu ("Modulate with ..."); the engine applies them every block
// (Engine.cpp, applyMods), on top of automation, in exports too.
#pragma once
#include "Doc.h"
#include "Form.h"
#include "Theme.h"

namespace ui {

class ModView : public juce::Component, private juce::ChangeListener {
public:
    explicit ModView(Doc& d) : doc(d) {
        addAndMakeVisible(form); doc.addChangeListener(this);
        form.changed = [this](bool final) { if (final) doc.commit(); else doc.live(); };
        build();
    }
    ~ModView() override { doc.removeChangeListener(this); }
    void resized() override { form.setBounds(getLocalBounds()); }
    void paint(juce::Graphics& g) override { fillPanel(g); }

    static us::Modulator newMod(Doc& doc, const std::string& kind) {
        us::Modulator m; m.id = us::newId(); m.kind = kind; int n = 1; for (auto& x : doc.p.mods) n += x.kind == kind;
        m.name = (kind == "env" ? "Follower " : kind == "cc" ? "Controller " : kind == "vel" ? "Velocity " : kind == "steps" ? "Steps " : "LFO ") + std::to_string(n);
        if (kind == "env") { for (auto& b : doc.p.buses) if (b.kind != "master") { m.src = b.id; break; } }
        if (kind == "cc") m.src = "74";   // a common "cutoff" controller
        if (kind == "steps") { m.sync = "1/16"; for (size_t i = 0; i < m.steps.size(); i++) m.steps[i] = (i % 4 == 0) ? 1.0 : (i % 2 == 0 ? 0.5 : 0.2); }
        return m;
    }
    static juce::String kindName(const std::string& k) { return k == "env" ? "envelope follower" : k == "cc" ? "MIDI controller" : k == "vel" ? "note velocity" : k == "steps" ? "step sequencer" : "LFO"; }

    // the 16 steps of a step-sequencer modulator: drag across the bars to draw values; the playing step is lit
    struct StepBars : juce::Component, private juce::Timer {
        Doc& doc; std::string id; std::function<void()> changed;
        StepBars(Doc& d, std::string i) : doc(d), id(std::move(i)) { startTimerHz(20); }
        us::Modulator* m() { for (auto& x : doc.p.mods) if (x.id == id) return &x; return nullptr; }
        void paint(juce::Graphics& g) override {
            auto* md = m(); if (!md) return; const int n = (int)md->steps.size(); const float w = getWidth() / (float)n, h = (float)getHeight();
            int cur = -1;
            if (doc.eng.isPlaying()) { const double beats = doc.eng.positionTicks() / us::PPQ; static const std::pair<const char*, double> tb[] = { { "1 bar", 4 }, { "1/2", 2 }, { "1/4", 1 }, { "1/8", 0.5 }, { "1/16", 0.25 }, { "1/8 triplet", 1.0 / 3 } };
                double L = 0.25; for (auto& [k, v] : tb) if (md->sync == k) L = v; cur = ((int)std::floor(beats / L) % n + n) % n; }
            g.setColour(BG); g.fillRoundedRectangle(getLocalBounds().toFloat(), 4);
            for (int i = 0; i < n; i++) { const float v = (float)md->steps[(size_t)i]; auto r = juce::Rectangle<float>(i * w + 1, h - v * (h - 2) - 1, w - 2, v * (h - 2));
                g.setColour(i == cur ? ACCENT2 : (i % 4 == 0 ? ACCENT : ACCENT.withAlpha(0.7f))); g.fillRoundedRectangle(r, 2); }
        }
        void set(const juce::MouseEvent& e) { auto* md = m(); if (!md) return; const int n = (int)md->steps.size(); const int i = juce::jlimit(0, n - 1, (int)(e.position.x / getWidth() * n));
            md->steps[(size_t)i] = juce::jlimit(0.0, 1.0, 1.0 - e.position.y / getHeight()); repaint(); doc.live(); }
        void mouseDown(const juce::MouseEvent& e) override { set(e); }
        void mouseDrag(const juce::MouseEvent& e) override { set(e); }
        void mouseUp(const juce::MouseEvent&) override { doc.commit(); }
        void timerCallback() override { if (doc.eng.isPlaying()) repaint(); }
    };

private:
    Doc& doc; Form form; juce::String sig;
    juce::String signature() const { juce::String s; for (auto& m : doc.p.mods) { s << m.id << m.kind << m.sync << (int)m.on; for (auto& t : m.targets) s << t.target; s << "|"; } return s; }
    void changeListenerCallback(juce::ChangeBroadcaster*) override { if (signature() != sig) build(); else form.pull(); }
    us::Modulator* mod(const std::string& id) { for (auto& m : doc.p.mods) if (m.id == id) return &m; return nullptr; }
    void build() {
        sig = signature(); form.clear();
        const int top = form.card("Modulation");
        form.button(top, "+ LFO", [this] { doc.p.mods.push_back(newMod(doc, "lfo")); doc.commit(); }, 110);
        form.button(top, "+ Envelope follower", [this] { doc.p.mods.push_back(newMod(doc, "env")); doc.commit(); }, 170);
        form.button(top, "+ MIDI controller", [this] { doc.p.mods.push_back(newMod(doc, "cc")); doc.commit(); }, 150);
        form.button(top, "+ Velocity", [this] { doc.p.mods.push_back(newMod(doc, "vel")); doc.commit(); }, 110);
        form.button(top, "+ Step sequencer", [this] { doc.p.mods.push_back(newMod(doc, "steps")); doc.commit(); }, 150);
        auto* hint = form.text(top, 420, 54);
        hint->setText(doc.p.mods.empty() ? u8("Add a modulator, then right-click any knob or fader (mixer, effects, rack) › Modulate with… to let it move that control.")
                                         : u8("Right-click any knob or fader › Modulate with… to add a target. Depth: how far it moves the control, either way."), juce::dontSendNotification);
        hint->setFont(font(FS * 0.85f)); hint->setColour(juce::Label::textColourId, DIM);
        static const std::vector<std::pair<std::string, juce::String>> shapes = { { "sine", "Sine" }, { "triangle", "Triangle" }, { "saw", "Saw" }, { "square", "Square" }, { "random", "Random (stepped)" } };
        static const std::vector<std::pair<std::string, juce::String>> syncs = { { "free", "Free (Hz)" }, { "4 bars", "4 bars" }, { "2 bars", "2 bars" }, { "1 bar", "1 bar" }, { "1/2", "1/2" }, { "1/4", "1/4" },
            { "1/8", "1/8" }, { "1/16", "1/16" }, { "1/4 triplet", "1/4 triplet" }, { "1/8 triplet", "1/8 triplet" } };
        for (auto& m : doc.p.mods) {
            const std::string id = m.id; const int c = form.card(juce::String(m.name) + u8(" · ") + kindName(m.kind));
            form.toggle(c, "On", [this, id] { auto* x = mod(id); return x && x->on; }, [this, id](bool v) { if (auto* x = mod(id)) x->on = v; }, 60);
            if (m.kind == "cc") {
                form.knob(c, "CC number", 0, 127, 74, [this, id] { auto* x = mod(id); return x ? (double)juce::String(x->src).getIntValue() : 74.0; }, [this, id](double v) { if (auto* x = mod(id)) x->src = std::to_string((int)std::round(v)); }, false, {}, 1);
            } else if (m.kind == "vel") {
                auto* t = form.text(c, 220, 40); t->setText("The velocity of the last note played (0 to full)", juce::dontSendNotification); t->setFont(font(FS * 0.82f)); t->setColour(juce::Label::textColourId, DIM);
            } else if (m.kind == "steps") {
                static const std::vector<std::pair<std::string, juce::String>> stepLen = { { "1/16", "1/16" }, { "1/8", "1/8" }, { "1/4", "1/4" }, { "1/8 triplet", "1/8 triplet" }, { "1/2", "1/2" }, { "1 bar", "1 bar" } };
                form.combo(c, "Step length", stepLen, [this, id] { auto* x = mod(id); return x ? x->sync : std::string("1/16"); }, [this, id](const std::string& v) { if (auto* x = mod(id)) x->sync = v; }, 110);
                auto bars = std::make_unique<StepBars>(doc, id); auto* raw = bars.get(); form.add(c, std::move(bars), [raw] { raw->repaint(); }, 320, 76);
            } else if (m.kind == "env") {
                std::vector<std::pair<std::string, juce::String>> buses; for (auto& b : doc.p.buses) buses.push_back({ b.id, doc.busLabel(b.id) + u8(" · ") + juce::String(b.name) });
                form.combo(c, "Follows bus", buses, [this, id] { auto* x = mod(id); return x ? x->src : std::string(); }, [this, id](const std::string& v) { if (auto* x = mod(id)) x->src = v; }, 150);
                form.knob(c, "Release", 0.02, 2, 0.2, [this, id] { auto* x = mod(id); return x ? x->rel : 0.2; }, [this, id](double v) { if (auto* x = mod(id)) x->rel = v; }, true, [](double v) { return juce::String(juce::roundToInt(v * 1000)) + " ms"; });
            } else {
                form.combo(c, "Shape", shapes, [this, id] { auto* x = mod(id); return x ? x->shape : std::string("sine"); }, [this, id](const std::string& v) { if (auto* x = mod(id)) x->shape = v; }, 130);
                form.combo(c, "Speed", syncs, [this, id] { auto* x = mod(id); return x ? x->sync : std::string("1/4"); }, [this, id](const std::string& v) { if (auto* x = mod(id)) x->sync = v; }, 120);
                if (m.sync == "free") form.knob(c, "Rate", 0.01, 20, 1, [this, id] { auto* x = mod(id); return x ? x->rate : 1.0; }, [this, id](double v) { if (auto* x = mod(id)) x->rate = v; }, true, [](double v) { return juce::String(v, v < 1 ? 2 : 1) + " Hz"; });
                form.knob(c, "Phase", 0, 1, 0, [this, id] { auto* x = mod(id); return x ? x->phase : 0.0; }, [this, id](double v) { if (auto* x = mod(id)) x->phase = v; }, false, [](double v) { return juce::String(juce::roundToInt(v * 360)) + u8("°"); });
            }
            for (size_t ti = 0; ti < m.targets.size(); ti++) {
                const std::string tgt = m.targets[ti].target; auto tg = doc.target(tgt);
                form.knob(c, tg ? tg->label.substring(0, 18) : juce::String(tgt).substring(0, 18), -1, 1, 0.3, [this, id, tgt] { if (auto* x = mod(id)) for (auto& t : x->targets) if (t.target == tgt) return t.amt; return 0.0; },
                          [this, id, tgt](double v) { if (auto* x = mod(id)) for (auto& t : x->targets) if (t.target == tgt) t.amt = v; }, false, [](double v) { return juce::String(juce::roundToInt(v * 100)) + "%"; });
            }
            if (m.targets.empty()) { auto* none = form.text(c, 200, 40); none->setText(u8("No targets yet: right-click a knob › Modulate with…"), juce::dontSendNotification); none->setFont(font(FS * 0.82f)); none->setColour(juce::Label::textColourId, DIM); }
            if (!m.targets.empty()) form.button(c, "Remove a target...", [this, id] {
                Menu mm; if (auto* x = mod(id)) for (auto& t : x->targets) { const auto tt = t.target; auto tg = doc.target(tt); mm.item(tg ? tg->label : juce::String(tt), [this, id, tt] { if (auto* y = mod(id)) { y->targets.erase(std::remove_if(y->targets.begin(), y->targets.end(), [&](auto& q) { return q.target == tt; }), y->targets.end()); doc.commit(); } }); }
                mm.show(atMouse()); }, 150);
            form.button(c, "Rename", [this, id] { if (auto* x = mod(id)) ask("Modulator name", juce::String(x->name), [this, id](juce::String v) { if (auto* y = mod(id); y && v.isNotEmpty()) { y->name = v.toStdString(); doc.commit(); build(); } }); }, 90);
            form.button(c, "Delete", [this, id] { doc.p.mods.erase(std::remove_if(doc.p.mods.begin(), doc.p.mods.end(), [&](auto& x) { return x.id == id; }), doc.p.mods.end()); doc.commit(); }, 80);
        }
        form.resized();
    }
};

}   // namespace ui
