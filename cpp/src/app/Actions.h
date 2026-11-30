// Your own actions and scripts. An action is a named list of existing commands (the ids the shortcuts use), run in
// order; a script is JavaScript (JUCE's engine) with a small API over the project. Either can have its own key.
// Kept in the settings ("userActions"), so they are there in every project.
//
// Script API (the object `us`):
//   us.action(id)                 run a built-in action ("play", "save", "v.mixer", "autoLast", ...)
//   us.get(target) / us.set(target, value)   any control by its target id ("bus:<id>:vol", "fx:<bus>:<slot>:<param>")
//   us.channels(), us.buses()     arrays of { id, name }; us.current() the selected channel id; us.select(id)
//   us.addNote(channel, beat, beats, note, velocity)   a note in the current pattern (beat 0 = its start)
//   us.bpm(), us.setBpm(v), us.toast(text), us.log(text), us.commit() (one undo step for what the script changed)
#pragma once
#include "Doc.h"
#include "Keys.h"
#include "Theme.h"
#if JUCE_MODULE_AVAILABLE_juce_javascript
#include <juce_javascript/juce_javascript.h>
#endif

namespace ui {

struct UserAction { juce::String name, key, kind = "steps", script; juce::StringArray steps; };

inline std::vector<UserAction> loadUserActions(juce::PropertiesFile* props) {
    std::vector<UserAction> v; if (!props) return v; const auto j = juce::JSON::parse(props->getValue("userActions", "[]"));
    if (auto* a = j.getArray()) for (auto& x : *a) { UserAction u; u.name = x.getProperty("name", "Action").toString(); u.key = x.getProperty("key", "").toString(); u.kind = x.getProperty("kind", "steps").toString(); u.script = x.getProperty("script", "").toString();
        if (auto* s = x.getProperty("steps", juce::var()).getArray()) for (auto& st : *s) u.steps.add(st.toString()); v.push_back(u); }
    return v;
}
inline void saveUserActions(juce::PropertiesFile* props, const std::vector<UserAction>& v) {
    if (!props) return; juce::Array<juce::var> a;
    for (auto& u : v) { auto* o = new juce::DynamicObject(); o->setProperty("name", u.name); o->setProperty("key", u.key); o->setProperty("kind", u.kind); o->setProperty("script", u.script);
        juce::Array<juce::var> s; for (auto& st : u.steps) s.add(st); o->setProperty("steps", s); a.add(juce::var(o)); }
    props->setValue("userActions", juce::JSON::toString(juce::var(a), true)); props->saveIfNeeded();
}
inline juce::String actionLabel(const juce::String& id) { for (auto& a : actions()) if (id == a.id) return a.label; return id; }

// runs an action or a script; `run` performs a built-in action id; returns what the script printed (or its error)
inline juce::String runUserAction(const UserAction& u, Doc& doc, std::function<void(const juce::String&)> run) {
    if (u.kind == "steps") { for (auto& s : u.steps) run(s); return {}; }
#if JUCE_MODULE_AVAILABLE_juce_javascript
    juce::String out; juce::JavascriptEngine js; js.maximumExecutionTime = juce::RelativeTime::seconds(5);
    auto* o = new juce::DynamicObject();
    using Args = const juce::var::NativeFunctionArgs&;
    auto argS = [](Args a, int i) { return i < a.numArguments ? a.arguments[i].toString() : juce::String(); };
    auto argD = [](Args a, int i, double d) { return i < a.numArguments ? (double)a.arguments[i] : d; };
    o->setMethod("action", [run, argS](Args a) { run(argS(a, 0)); return juce::var(); });
    o->setMethod("get", [&doc, argS](Args a) { auto t = doc.target(argS(a, 0).toStdString()); return t ? juce::var(t->get()) : juce::var(); });
    o->setMethod("set", [&doc, argS, argD](Args a) { auto t = doc.target(argS(a, 0).toStdString()); if (!t) return juce::var(false); t->set(juce::jlimit(t->min, t->max, argD(a, 1, t->get()))); doc.live(); return juce::var(true); });
    o->setMethod("channels", [&doc](Args) { juce::Array<juce::var> r; for (auto& c : doc.p.channels) { auto* x = new juce::DynamicObject(); x->setProperty("id", juce::String(c.id)); x->setProperty("name", juce::String(c.name)); r.add(juce::var(x)); } return juce::var(r); });
    o->setMethod("buses", [&doc](Args) { juce::Array<juce::var> r; for (auto& b : doc.p.buses) { auto* x = new juce::DynamicObject(); x->setProperty("id", juce::String(b.id)); x->setProperty("name", juce::String(b.name)); r.add(juce::var(x)); } return juce::var(r); });
    o->setMethod("current", [&doc](Args) { return juce::var(juce::String(doc.ch)); });
    o->setMethod("select", [&doc, argS](Args a) { doc.selectChannel(argS(a, 0).toStdString()); return juce::var(); });
    o->setMethod("addNote", [&doc, argS, argD](Args a) {
        auto* pt = doc.patt(); if (!pt) return juce::var(false); us::Note n; n.id = us::newId(); n.t = argD(a, 1, 0) * us::PPQ; n.d = std::max(1.0, argD(a, 2, 0.25) * us::PPQ);
        n.n = juce::jlimit(0, 127, (int)argD(a, 3, 60)); n.v = juce::jlimit(0.0, 1.0, argD(a, 4, 0.8)); pt->notes[argS(a, 0).toStdString()].push_back(n); return juce::var(true); });
    o->setMethod("bpm", [&doc](Args) { return juce::var(doc.p.bpm); });
    o->setMethod("setBpm", [&doc, argD](Args a) { doc.p.bpm = juce::jlimit(20.0, 999.0, argD(a, 0, doc.p.bpm)); return juce::var(); });
    o->setMethod("toast", [argS](Args a) { toast(argS(a, 0)); return juce::var(); });
    o->setMethod("log", [&out, argS](Args a) { out << argS(a, 0) << "\n"; return juce::var(); });
    o->setMethod("commit", [&doc](Args) { doc.commit(); return juce::var(); });
    js.registerNativeObject("us", o);
    const auto r = js.execute(u.script);
    doc.commit();   // whatever the script changed is one undo step
    if (r.failed()) out << "Error: " << r.getErrorMessage();
    return out;
#else
    juce::ignoreUnused(doc, run); return "Scripts are not available in this build";
#endif
}

// the Actions & scripts window: your actions, each with a key, and an editor for the one being changed
class ActionsPanel : public juce::Component {
public:
    std::function<void(const juce::String&)> run; Doc& doc;
    explicit ActionsPanel(Doc& d) : doc(d) { list = loadUserActions(doc.props); build(); setSize(720, 520); }
    void resized() override { layout(); }
    void paint(juce::Graphics& g) override {
        g.fillAll(BG2); g.setColour(TEXT); g.setFont(fontB(FS * 1.1f)); g.drawText("Your actions and scripts", 14, 10, 400, 24, juce::Justification::centredLeft);
        g.setColour(DIM); g.setFont(font(FS * 0.82f)); g.drawFittedText("An action runs a list of commands in order; a script is JavaScript with access to the project (the `us` object). Give either a key.", 14, 34, getWidth() - 28, 30, juce::Justification::topLeft, 2);
        if (editing >= 0) { g.setColour(LINE); g.fillRect(14, splitY - 6, getWidth() - 28, 1); }
    }
private:
    std::vector<UserAction> list; int editing = -1; int splitY = 0;
    juce::OwnedArray<juce::Component> parts; juce::TextEditor code, output;
    struct KeyBtn : Btn { std::function<void(const juce::String&)> onKey; bool listening = false; juce::String old;
        explicit KeyBtn(const juce::String& t) : Btn(t) { sm = true; monoFont = true; setWantsKeyboardFocus(true); setTooltip("Click, then press a key combination (Esc clears)"); }
        void clicked() override { listening = true; old = getButtonText(); setButtonText(u8("Press keys…")); grabKeyboardFocus(); }
        bool keyPressed(const juce::KeyPress& k) override { if (!listening) return false; listening = false; if (k == juce::KeyPress::escapeKey) { if (onKey) onKey({}); return true; } const auto c = comboOf(k); if (c.isEmpty()) { setButtonText(old); return true; } if (onKey) onKey(c); return true; }
        void focusLost(FocusChangeType) override { if (listening) { listening = false; setButtonText(old); } } };
    template <class T> T* part(T* p) { parts.add(p); addAndMakeVisible(p); return p; }
    void save() { saveUserActions(doc.props, list); }
    void build() {
        parts.clear(); removeChildComponent(&code); removeChildComponent(&output);
        for (int i = 0; i < (int)list.size(); i++) {
            auto& u = list[(size_t)i];
            auto* nm = part(new Btn(u.name + (u.kind == "script" ? "  (script)" : "  (" + juce::String(u.steps.size()) + " steps)"), Btn::Text)); nm->getProperties().set("row", i); nm->getProperties().set("col", 0);
            nm->onClick = [this, i] { ask("Name", list[(size_t)i].name, [this, i](juce::String v) { if (v.isNotEmpty()) { list[(size_t)i].name = v; save(); build(); } }); };
            auto* kb = part(new KeyBtn(u.key.isEmpty() ? juce::String("no key") : keyLabel(u.key))); kb->getProperties().set("row", i); kb->getProperties().set("col", 1);
            kb->onKey = [this, i](const juce::String& c) { list[(size_t)i].key = c; save(); build(); if (c.isNotEmpty()) { const auto other = [&] { for (auto& a : actions()) if (keyOf(a.id) == c) return juce::String(a.label); return juce::String(); }(); toast(other.isNotEmpty() ? keyLabel(c) + u8(" is also “") + other + u8("”: yours runs instead") : "Set to " + keyLabel(c)); } };
            auto* ed = part(new Btn(editing == i ? "Close" : "Edit")); ed->getProperties().set("row", i); ed->getProperties().set("col", 2); ed->onClick = [this, i] { editing = editing == i ? -1 : i; build(); };
            auto* rn = part(new Btn("Run")); rn->getProperties().set("row", i); rn->getProperties().set("col", 3); rn->primary = true;
            rn->onClick = [this, i] { const auto out = runUserAction(list[(size_t)i], doc, run); if (editing == i && list[(size_t)i].kind == "script") output.setText(out.isEmpty() ? juce::String("(ran, printed nothing)") : out, false); else if (out.isNotEmpty()) toast(out.upToFirstOccurrenceOf("\n", false, false)); };
            auto* rm = part(new Btn(u8("✕"))); rm->getProperties().set("row", i); rm->getProperties().set("col", 4); rm->onClick = [this, i] { list.erase(list.begin() + i); if (editing >= (int)list.size()) editing = -1; save(); build(); };
        }
        auto* addS = part(new Btn("+ Action (steps)")); addS->getProperties().set("row", (int)list.size()); addS->getProperties().set("col", 0);
        addS->onClick = [this] { UserAction u; u.name = "My action " + juce::String((int)list.size() + 1); list.push_back(u); editing = (int)list.size() - 1; save(); build(); };
        auto* addJ = part(new Btn("+ Script")); addJ->getProperties().set("row", (int)list.size()); addJ->getProperties().set("col", 1);
        addJ->onClick = [this] { UserAction u; u.kind = "script"; u.name = "My script " + juce::String((int)list.size() + 1);
            u.script = "// e.g. a four-on-the-floor kick in the current pattern\nvar ch = us.current();\nfor (var b = 0; b < 4; b++) us.addNote(ch, b, 0.25, 36, 0.9);\nus.toast('Added 4 kicks');\n"; list.push_back(u); editing = (int)list.size() - 1; save(); build(); };
        if (editing >= 0 && editing < (int)list.size()) {
            auto& u = list[(size_t)editing];
            if (u.kind == "steps") {
                for (int s = 0; s < u.steps.size(); s++) {
                    auto* l = part(new Btn(juce::String(s + 1) + ". " + actionLabel(u.steps[s]), Btn::Text)); l->getProperties().set("step", s); l->getProperties().set("col", 0);
                    auto* x = part(new Btn(u8("✕"))); x->getProperties().set("step", s); x->getProperties().set("col", 1); x->onClick = [this, s] { list[(size_t)editing].steps.remove(s); save(); build(); };
                }
                auto* add = part(new Btn(u8("+ Add a step…"))); add->getProperties().set("step", u.steps.size()); add->getProperties().set("col", 0);
                add->onClick = [this, add] { Menu m; for (auto& [scope, title] : scopes()) { Menu sm; for (auto& a : actions()) if (juce::String(a.scope) == scope) { const juce::String id = a.id; sm.item(a.label, [this, id] { list[(size_t)editing].steps.add(id); save(); build(); }); } m.sub(title, sm); } m.show(at(add)); };
            } else {
                code.setMultiLine(true, false); code.setReturnKeyStartsNewLine(true); code.setTabKeyUsedAsCharacter(true); code.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 14.f, juce::Font::plain));
                code.setColour(juce::TextEditor::backgroundColourId, BG); code.setColour(juce::TextEditor::textColourId, TEXT); code.setText(u.script, false);
                code.onTextChange = [this] { if (editing >= 0) { list[(size_t)editing].script = code.getText(); save(); } }; addAndMakeVisible(code);
                output.setMultiLine(true, false); output.setReadOnly(true); output.setFont(juce::FontOptions(juce::Font::getDefaultMonospacedFontName(), 12.f, juce::Font::plain));
                output.setColour(juce::TextEditor::backgroundColourId, BG); output.setColour(juce::TextEditor::textColourId, DIM); if (output.isEmpty()) output.setText("Output appears here (us.log).", false); addAndMakeVisible(output);
            }
        }
        layout(); repaint();
    }
    void layout() {
        const int rowH = 30, x0 = 14; int y = 70; static const int colX[] = { 0, 300, 420, 490, 560 }, colW[] = { 290, 110, 64, 64, 34 };
        for (auto* p : parts) if (p->getProperties().contains("row")) { const int r = p->getProperties()["row"], c = p->getProperties()["col"]; p->setBounds(x0 + colX[c], y + r * rowH, c == 0 && r == (int)list.size() ? 150 : colW[c], rowH - 6);
            if (r == (int)list.size() && c == 1) p->setBounds(x0 + 160, y + r * rowH, 110, rowH - 6); }
        y += ((int)list.size() + 1) * rowH + 14; splitY = y;
        for (auto* p : parts) if (p->getProperties().contains("step")) { const int s = p->getProperties()["step"], c = p->getProperties()["col"]; p->setBounds(x0 + (c == 0 ? 0 : 420), y + s * 28, c == 0 ? 410 : 34, 22); }
        if (code.isVisible() && code.getParentComponent() == this) { const int h = getHeight() - y - 14; code.setBounds(x0, y, getWidth() - 28, std::max(80, h * 7 / 10)); output.setBounds(x0, code.getBottom() + 6, getWidth() - 28, std::max(40, getHeight() - code.getBottom() - 20)); }
    }
};

}   // namespace ui
