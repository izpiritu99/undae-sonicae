// Mastering: an album page apart from sequencing and mixing. The songs (saved project files) in order with a title, a
// gain trim and the gap after each; the album's title and artist; one mastering chain (built-in effects) for every song;
// a loudness target and a peak ceiling. Export renders every song afresh from its file (so changes to a song are always
// picked up), masters it, and writes numbered, tagged files and one continuous album file (engine/Album.h).
#pragma once
#include <thread>
#include "Doc.h"
#include "Form.h"
#include "Theme.h"
#include "engine/Album.h"

namespace ui {

class MasterView : public juce::Component {
public:
    explicit MasterView(Doc& d) : doc(d) {
        addAndMakeVisible(form); load();
        form.changed = [this](bool final) { if (final) save(); };
        build();
    }
    ~MasterView() override { alive->store(false); }
    void resized() override { form.setBounds(getLocalBounds()); }
    void paint(juce::Graphics& g) override { fillPanel(g); }

private:
    Doc& doc; Form form; us::Album a; std::unique_ptr<juce::FileChooser> chooser; std::shared_ptr<std::atomic<bool>> alive = std::make_shared<std::atomic<bool>>(true);
    void load() { if (doc.props) a = us::albumFromVar(juce::JSON::parse(doc.props->getValue("album", "{}"))); }
    void save() { if (doc.props) { doc.props->setValue("album", juce::JSON::toString(us::albumToVar(a), true)); doc.props->saveIfNeeded(); } }
    void rebuild() { save(); juce::MessageManager::callAsync([sp = juce::Component::SafePointer<MasterView>(this)] { if (sp) sp->build(); }); }
    static juce::String titleOf(const juce::File& f) { try { auto p = us::loadProject(f); if (!p.name.empty()) return juce::String(p.name); } catch (...) {} return f.getFileNameWithoutExtension().upToFirstOccurrenceOf(".", false, false); }

    void build() {
        form.clear();
        const int alb = form.card("Album");
        auto* info = form.text(alb, 300, 40); info->setText(juce::String(a.title) + (a.artist.empty() ? juce::String() : u8("  ·  ") + juce::String(a.artist)) + "\n" + juce::String((int)a.tracks.size()) + " songs", juce::dontSendNotification); info->setFont(fontB(FS));
        form.button(alb, u8("Album title…"), [this] { ask("Album title", juce::String(a.title), [this](juce::String v) { if (v.isNotEmpty()) { a.title = v.toStdString(); rebuild(); } }); }, 120);
        form.button(alb, u8("Artist…"), [this] { ask("Artist", juce::String(a.artist), [this](juce::String v) { a.artist = v.toStdString(); rebuild(); }); }, 90);

        const int tr = form.card("Songs, in order");
        form.button(tr, u8("+ Add songs…"), [this] {
            chooser = std::make_unique<juce::FileChooser>("Songs for the album", doc.file.exists() ? doc.file.getParentDirectory() : juce::File::getSpecialLocation(juce::File::userMusicDirectory), "*.json");
            chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::canSelectMultipleItems, [this](const juce::FileChooser& fc) {
                for (auto& f : fc.getResults()) if (f.existsAsFile()) a.tracks.push_back({ f.getFullPathName().toStdString(), titleOf(f).toStdString(), 0, 2 }); rebuild(); }); }, 130);
        form.button(tr, "+ This project", [this] { if (!doc.file.existsAsFile()) { toast("Save this project first (the album uses saved files)"); return; } a.tracks.push_back({ doc.file.getFullPathName().toStdString(), juce::String(doc.p.name).toStdString(), 0, 2 }); rebuild(); }, 130);
        if (a.tracks.empty()) { auto* t = form.text(tr, 320, 40); t->setText("No songs yet. Add saved project files; they are rendered afresh at export, so later changes are included.", juce::dontSendNotification); t->setFont(font(FS * 0.85f)); t->setColour(juce::Label::textColourId, DIM); }
        for (size_t k = 0; k < a.tracks.size(); k++) {
            const int c = form.card(juce::String(k + 1) + ". " + juce::String(a.tracks[k].title));
            form.knob(c, "Gain", -12, 12, 0, [this, k] { return k < a.tracks.size() ? a.tracks[k].gainDb : 0.0; }, [this, k](double v) { if (k < a.tracks.size()) a.tracks[k].gainDb = v; }, false, [](double v) { return juce::String(v, 1) + " dB"; });
            form.knob(c, "Gap after", 0, 10, 2, [this, k] { return k < a.tracks.size() ? a.tracks[k].gapSec : 2.0; }, [this, k](double v) { if (k < a.tracks.size()) a.tracks[k].gapSec = v; }, false, [](double v) { return juce::String(v, 1) + " s"; });
            form.button(c, u8("↑"), [this, k] { if (k > 0) { std::swap(a.tracks[k], a.tracks[k - 1]); rebuild(); } }, 40);
            form.button(c, u8("↓"), [this, k] { if (k + 1 < a.tracks.size()) { std::swap(a.tracks[k], a.tracks[k + 1]); rebuild(); } }, 40);
            form.button(c, u8("Title…"), [this, k] { ask("Song title", juce::String(a.tracks[k].title), [this, k](juce::String v) { if (v.isNotEmpty() && k < a.tracks.size()) { a.tracks[k].title = v.toStdString(); rebuild(); } }); }, 70);
            form.button(c, "Remove", [this, k] { if (k < a.tracks.size()) { a.tracks.erase(a.tracks.begin() + (long)k); rebuild(); } }, 80);
        }

        const int ch = form.card("Mastering chain (every song)");
        form.button(ch, "+ Add effect", [this] {
            Menu m; for (auto& [cat, types] : fxCategories()) { Menu sm; for (auto& t : types) if (auto* sp = fxSpec(t)) sm.item(sp->name, [this, t] { a.chain.push_back(newFx(t)); rebuild(); }); m.sub(cat, sm); }
            m.show(atMouse()); }, 130);
        if (a.chain.empty()) { auto* t = form.text(ch, 300, 40); t->setText(u8("Empty: the songs go straight to the loudness stage. A typical chain: Passive EQ, Bus compressor, Tape machine."), juce::dontSendNotification); t->setFont(font(FS * 0.85f)); t->setColour(juce::Label::textColourId, DIM); }
        for (size_t i = 0; i < a.chain.size(); i++) {
            const auto* sp = fxSpec(a.chain[i].type); if (!sp) continue;
            const int c = form.card(juce::String(i + 1) + ". " + sp->name);
            form.toggle(c, "On", [this, i] { return i < a.chain.size() && a.chain[i].on; }, [this, i](bool v) { if (i < a.chain.size()) a.chain[i].on = v; }, 60);
            for (auto& q : sp->params) {
                const std::string k = q.k;
                if (!q.opts.empty()) {
                    if (q.opts[0].rfind("@", 0) == 0) continue;   // bus / sample lists mean nothing here
                    std::vector<std::pair<std::string, juce::String>> opts; for (auto& o : q.opts) opts.push_back({ o, juce::String(o) });
                    form.combo(c, q.label, opts, [this, i, k, d = q.opts[0]] { return i < a.chain.size() ? a.chain[i].str(k.c_str(), d) : d; }, [this, i, k](const std::string& v) { if (i < a.chain.size()) a.chain[i].p.set(juce::Identifier(k), juce::String(v)); }, 110);
                } else form.knob(c, q.label, q.lo, q.hi, q.def, [this, i, k, d = q.def] { return i < a.chain.size() ? a.chain[i].num(k.c_str(), d) : d; }, [this, i, k](double v) { if (i < a.chain.size()) a.chain[i].p.set(juce::Identifier(k), v); }, q.expo);
            }
            form.button(c, u8("↑"), [this, i] { if (i > 0) { std::swap(a.chain[i], a.chain[i - 1]); rebuild(); } }, 40);
            form.button(c, "Remove", [this, i] { if (i < a.chain.size()) { a.chain.erase(a.chain.begin() + (long)i); rebuild(); } }, 80);
        }

        const int ld = form.card("Loudness and export");
        form.knob(ld, "Target", -24, -6, -14, [this] { return a.lufs; }, [this](double v) { a.lufs = v; }, false, [](double v) { return juce::String(v, 1) + " LUFS"; });
        form.knob(ld, "Ceiling", -3, 0, -1, [this] { return a.ceilingDb; }, [this](double v) { a.ceilingDb = v; }, false, [](double v) { return juce::String(v, 1) + " dB"; });
        form.toggle(ld, "Match each song", [this] { return a.matchEach; }, [this](bool v) { a.matchEach = v; }, 150);
        form.combo(ld, "Files", { { "wav24", "WAV 24-bit" }, { "wav16", "WAV 16-bit (CD)" }, { "flac", "FLAC" } }, [this] { return a.format; }, [this](const std::string& v) { a.format = v; }, 140);
        form.button(ld, u8("Export album…"), [this] { exportDialog(); }, 140);
        auto* hint = form.text(ld, 340, 54); hint->setText("Match each song: every song reaches the target. Off: one gain for the album, so quieter songs stay quieter. -14 LUFS suits streaming, -9 to -8 is loud.", juce::dontSendNotification);
        hint->setFont(font(FS * 0.8f)); hint->setColour(juce::Label::textColourId, DIM);
        form.resized();
    }

    void exportDialog() {
        save(); if (a.tracks.empty()) { toast("Add songs to the album first"); return; }
        chooser = std::make_unique<juce::FileChooser>("Folder for the album", juce::File::getSpecialLocation(juce::File::userMusicDirectory));
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this](const juce::FileChooser& fc) {
            const auto dir = fc.getResult(); if (dir == juce::File()) return;
            const auto out = dir.getChildFile(juce::File::createLegalFileName(juce::String(a.title))); const auto album = a; auto live = alive;
            toast(u8("Mastering the album… (it renders every song)"));
            std::thread([album, out, live] {
                const auto err = us::exportAlbum(album, out, 48000, [live](double p, const juce::String& what) { if (!live->load()) return; juce::MessageManager::callAsync([p, what] { toast(what + u8(" · ") + juce::String(juce::roundToInt(p * 100)) + "%"); }); });
                juce::MessageManager::callAsync([err, out] { if (err.empty()) { toast("Album exported to " + out.getFullPathName()); out.revealToUser(); } else message("Album export", juce::String(err)); });
            }).detach();
        });
    }
};

}   // namespace ui
