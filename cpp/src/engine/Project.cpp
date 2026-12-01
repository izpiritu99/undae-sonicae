#include "Project.h"
#include <cmath>
#include <cstring>
#include <stdexcept>

namespace us {

static double num(const juce::var& o, const char* k, double def) {
    const juce::var v = o.getProperty(k, juce::var());
    if (v.isDouble() || v.isInt() || v.isInt64()) return (double)v;
    if (v.isBool()) return (bool)v ? 1 : 0;
    return def;
}
static bool flag(const juce::var& o, const char* k, bool def) { const juce::var v = o.getProperty(k, juce::var()); return v.isVoid() || v.isUndefined() ? def : (bool)v; }
static std::string str(const juce::var& o, const char* k, const std::string& def) { const juce::var v = o.getProperty(k, juce::var()); return v.isString() ? v.toString().toStdString() : def; }
static bool has(const juce::var& o, const char* k) { return o.hasProperty(k); }

double FxSlot::num(const char* k, double def) const { const juce::var* v = p.getVarPointer(k); return v && (v->isDouble() || v->isInt() || v->isInt64()) ? (double)*v : def; }
std::string FxSlot::str(const char* k, const std::string& def) const { const juce::var* v = p.getVarPointer(k); return v && v->isString() ? v->toString().toStdString() : def; }

static EnvP envOf(const juce::var& o, EnvP d) { if (!o.isObject()) return d; return { num(o, "a", d.a), num(o, "d", d.d), num(o, "s", d.s), num(o, "r", d.r) }; }

static SynthP synthOf(const juce::var& o) {
    SynthP s;
    if (auto* arr = o.getProperty("osc", juce::var()).getArray())
        for (int i = 0; i < 3 && i < arr->size(); i++) {
            const juce::var& x = (*arr)[i]; OscP& O = s.osc[i];
            O.on = flag(x, "on", i == 0); O.wave = str(x, "wave", O.wave); O.wave2 = str(x, "wave2", "sine");
            O.oct = num(x, "oct", 0); O.semi = num(x, "semi", 0); O.fine = num(x, "fine", 0); O.level = num(x, "level", 0.8); O.morph = num(x, "morph", 0); O.pan = num(x, "pan", 0);
        }
    s.uni = (int)num(o, "uni", 1); s.detune = num(o, "detune", 14); s.spread = num(o, "spread", 0.5); s.drift = num(o, "drift", 0);
    s.sub = num(o, "sub", 0); s.subWave = str(o, "subWave", "sine"); s.subOct = num(o, "subOct", -1); s.noise = num(o, "noise", 0); s.noiseTone = num(o, "noiseTone", 1);
    s.fm = num(o, "fm", 0); s.ring = num(o, "ring", 0);
    if (const juce::var pm = o.getProperty("model", juce::var()); pm.isObject()) { s.pm.type = str(pm, "type", "off"); s.pm.mat = str(pm, "mat", "bar"); s.pm.decay = num(pm, "decay", 2);
        s.pm.bright = num(pm, "bright", 0.6); s.pm.pos = num(pm, "pos", 0.2); s.pm.hard = num(pm, "hard", 0.5); s.pm.level = num(pm, "level", 0.8); }
    auto filt = [](const juce::var& f, FilterP d) { if (!f.isObject()) { d.on = false; return d; } d.on = flag(f, "on", d.on); d.type = str(f, "type", d.type); d.cutoff = num(f, "cutoff", d.cutoff); d.q = num(f, "q", d.q); d.env = num(f, "env", 0); d.key = num(f, "key", 0); d.drive = num(f, "drive", 0); return d; };
    s.f1 = filt(o.getProperty("filter", juce::var()), FilterP{});
    FilterP f2d; f2d.on = false; f2d.type = "highpass"; f2d.cutoff = 200; s.f2 = filt(o.getProperty("filter2", juce::var()), f2d);
    s.froute = str(o, "froute", "serial");
    const juce::var sh = o.getProperty("shaper", juce::var()); s.shaperType = str(sh, "type", "off"); s.shaperAmt = num(sh, "amt", 0.3);
    s.aenv = envOf(o.getProperty("aenv", juce::var()), s.aenv); s.fenv = envOf(o.getProperty("fenv", juce::var()), s.fenv);
    s.menv = envOf(o.getProperty("menv", juce::var()), s.menv); s.menv2 = envOf(o.getProperty("menv2", juce::var()), s.menv2);
    if (auto* arr = o.getProperty("lfo", juce::var()).getArray())
        for (int i = 0; i < 3 && i < arr->size(); i++) { const juce::var& x = (*arr)[i]; s.lfo[i] = { str(x, "wave", "sine"), num(x, "rate", 1), num(x, "sync", 0), num(x, "fade", 0) }; }
    if (auto* arr = o.getProperty("mod", juce::var()).getArray())
        for (auto& x : *arr) s.mod.push_back({ str(x, "src", "none"), str(x, "dst", "none"), num(x, "amt", 0) });
    if (auto* arr = o.getProperty("macro", juce::var()).getArray()) for (int i = 0; i < 4 && i < arr->size(); i++) s.macro[i] = (double)(*arr)[i];
    s.mode = str(o, "mode", "poly"); s.glide = num(o, "glide", 0); s.voices = (int)num(o, "voices", 8); s.vel = num(o, "vel", 0.6); s.gain = num(o, "gain", 0.7); s.bendRange = num(o, "bendRange", 2);
    return s;
}

void songFromVar(Project& p, const juce::var& song) {
    p.clips.clear(); p.audio.clear(); p.autos.clear(); p.markers.clear();
    p.tracks = (int)num(song, "tracks", 6);
    if (auto* arr = song.getProperty("clips", juce::var()).getArray())
        for (auto& c : *arr) p.clips.push_back({ str(c, "id", ""), str(c, "pat", ""), str(c, "color", ""), (int)num(c, "track", 0), num(c, "start", 0), num(c, "len", 1), num(c, "off", 0), flag(c, "mute", false), str(c, "group", "") });
    if (auto* arr = song.getProperty("audio", juce::var()).getArray())
        for (auto& a : *arr) {
            AudioClip x; x.id = str(a, "id", ""); x.sample = str(a, "sample", ""); x.name = str(a, "name", ""); x.bus = str(a, "bus", "master");
            x.track = (int)num(a, "track", 0); x.start = num(a, "start", 0); x.len = num(a, "len", 1); x.off = num(a, "off", 0); x.gain = num(a, "gain", 1);
            x.bpm = num(a, "bpm", 0); x.stretch = flag(a, "stretch", true); x.mute = flag(a, "mute", false); x.color = str(a, "color", ""); x.group = str(a, "group", "");
            p.audio.push_back(std::move(x));
        }
    if (auto* arr = song.getProperty("auto", juce::var()).getArray())
        for (auto& l : *arr) {
            AutoLane lane; lane.id = str(l, "id", ""); if (lane.id.empty()) lane.id = newId(); lane.target = str(l, "target", "");
            auto readPts = [](const juce::var& o, std::vector<AutoPt>& v) { if (auto* pts = o.getProperty("pts", juce::var()).getArray()) for (auto& q : *pts) v.push_back({ num(q, "t", 0), num(q, "v", 0) }); };
            if (auto* cl = l.getProperty("clips", juce::var()).getArray())
                for (auto& c : *cl) { AutoClip z; z.id = str(c, "id", ""); if (z.id.empty()) z.id = newId(); z.color = str(c, "color", ""); z.track = c.hasProperty("track") ? (int)num(c, "track", 0) : -1; z.start = num(c, "start", 0); z.len = std::max(1e-3, num(c, "len", 4)); z.mute = flag(c, "mute", false); readPts(c, z.pts); z.sortPts(); lane.clips.push_back(std::move(z)); }
            else {   // older files: one envelope over the whole song, now one clip from the start that covers it
                AutoClip z; z.id = newId(); z.track = -1; readPts(l, z.pts); z.sortPts(); const double B = p.bar();
                z.len = std::max({ 1.0, (double)p.songBars(), z.pts.empty() ? 0.0 : std::ceil(z.pts.back().t / B + 1e-6) }); if (z.pts.empty()) z.pts.push_back({ 0, 0 });
                lane.clips.push_back(std::move(z));
            }
            p.autos.push_back(std::move(lane));
        }
    // clips from before automation sat on tracks (each lane was its own row): each lane gets a track of its own below the music
    { int next = p.tracks; for (auto& l : p.autos) { bool any = false; for (auto& c : l.clips) if (c.track < 0) { c.track = next; any = true; } if (any) next++; } p.tracks = next; }
    if (auto* arr = song.getProperty("markers", juce::var()).getArray()) for (auto& m : *arr) p.markers.push_back({ str(m, "id", newId()), str(m, "name", ""), num(m, "t", 0) });
}

Project parseProject(const juce::var& root) {
    juce::var P = root.hasProperty("project") ? root.getProperty("project", juce::var()) : root;
    if (!P.isObject() || !P.getProperty("channels", juce::var()).isArray()) throw std::runtime_error("That is not an Undae Sonicae project file");
    Project pr; pr.raw = juce::JSON::parse(juce::JSON::toString(P));   // a private deep copy
    pr.name = str(P, "name", "Untitled"); pr.bpm = num(P, "bpm", 120); pr.swing = num(P, "swing", 0); pr.swingDiv = (int)num(P, "swingDiv", 16); pr.masterPitch = num(P, "masterPitch", 0); pr.xfader = num(P, "xfader", 0.5);
    const juce::var key = P.getProperty("key", juce::var()); pr.keyRoot = (int)num(key, "root", 0); pr.keyScale = str(key, "scale", "chromatic");
    const juce::var sig = P.getProperty("sig", juce::var()); pr.sigN = (int)num(sig, "n", 4); pr.sigD = (int)num(sig, "d", 4);
    for (auto& c : *P.getProperty("channels", juce::var()).getArray()) {
        Channel ch;
        ch.id = str(c, "id", ""); ch.name = str(c, "name", ""); ch.type = str(c, "type", "sample"); ch.color = str(c, "color", "#5aa9ff");
        ch.vol = num(c, "vol", 0.8); ch.pan = num(c, "pan", 0); ch.mute = flag(c, "mute", false); ch.solo = flag(c, "solo", false);
        ch.bus = str(c, "bus", "master"); ch.root = (int)num(c, "root", 60); ch.sample = str(c, "sample", "inst:keys");
        ch.tune = num(c, "tune", 0); ch.fine = num(c, "fine", 0); ch.start = num(c, "start", 0); ch.att = num(c, "att", 0); ch.rel = num(c, "rel", 0.08);
        ch.gate = flag(c, "gate", false); ch.rev = flag(c, "rev", false); ch.cut = flag(c, "cut", false); ch.choke = (int)num(c, "choke", 0);
        const juce::var sy = c.getProperty("synth", juce::var()); if (sy.isObject()) ch.synth = synthOf(sy);
        if (const juce::var gr = c.getProperty("gran", juce::var()); gr.isObject()) { auto& G = ch.gran; G.on = flag(gr, "on", false); G.pos = num(gr, "pos", 0.3); G.scan = num(gr, "scan", 0); G.size = num(gr, "size", 0.08);
            G.density = num(gr, "density", 24); G.jitter = num(gr, "jitter", 0.03); G.spray = num(gr, "spray", 0); G.spread = num(gr, "spread", 0.6); G.rev = num(gr, "rev", 0); }
        if (const juce::var ar = c.getProperty("arp", juce::var()); ar.isObject()) { auto& A = ch.arp; A.on = flag(ar, "on", false); A.mode = str(ar, "mode", "up"); A.rate = str(ar, "rate", "1/16");
            A.oct = (int)num(ar, "oct", 1); A.gate = num(ar, "gate", 0.6); A.steps = (int)num(ar, "steps", 0xFFFF); A.len = (int)num(ar, "len", 16); }
        if (const juce::var xv = c.getProperty("xf", juce::var()); xv.isObject()) { auto& X = ch.xf; X.on = flag(xv, "on", false); X.transpose = (int)num(xv, "transpose", 0); X.lo = (int)num(xv, "lo", 0); X.hi = (int)num(xv, "hi", 127);
            X.velScale = num(xv, "velScale", 1); X.velCurve = num(xv, "velCurve", 0); X.velFixed = num(xv, "velFixed", 0); }
        ch.slice = flag(c, "slice", false); if (auto* sl = c.getProperty("slices", juce::var()).getArray()) for (auto& v : *sl) ch.slices.push_back((double)v);
        if (auto* zs = c.getProperty("zones", juce::var()).getArray()) for (auto& z : *zs) {
            Zone Z; Z.sample = str(z, "sample", ""); Z.lo = (int)num(z, "lo", 0); Z.hi = (int)num(z, "hi", 127); Z.root = (int)num(z, "root", 60); Z.vlo = (int)num(z, "vlo", 0); Z.vhi = (int)num(z, "vhi", 127); Z.gain = num(z, "gain", 0);
            if (!Z.sample.empty()) ch.zones.push_back(Z);
        }
        if (const juce::var iv = c.getProperty("inst", juce::var()); iv.isObject()) { ch.inst.type = str(iv, "type", ""); if (auto* po = iv.getProperty("p", juce::var()).getDynamicObject()) ch.inst.p = po->getProperties(); }
        ch.plug = c.getProperty("plug", juce::var()); ch.group = str(c, "group", "");
        pr.channels.push_back(std::move(ch));
    }
    for (auto& p : *P.getProperty("patterns", juce::var()).getArray()) {
        Pattern pt; pt.id = str(p, "id", ""); pt.name = str(p, "name", ""); pt.color = str(p, "color", ""); pt.bars = num(p, "bars", 1);
        const juce::var lp = p.getProperty("loop", juce::var()); if (lp.isObject()) pt.loop = { flag(lp, "on", false), num(lp, "a", 0), num(lp, "b", 0) };
        if (auto* obj = p.getProperty("notes", juce::var()).getDynamicObject())
            for (auto& kv : obj->getProperties()) {
                auto& list = pt.notes[kv.name.toString().toStdString()];
                if (auto* arr = kv.value.getArray())
                    for (auto& n : *arr) {
                        Note x; x.id = str(n, "id", ""); if (x.id.empty()) x.id = newId(); x.t = num(n, "t", 0); x.d = num(n, "d", STEP); x.n = (int)num(n, "n", 60); x.v = num(n, "v", 0.8);
                        x.pan = num(n, "pan", 0); x.fine = num(n, "fine", 0); x.rel = num(n, "rel", 0); x.cut = num(n, "cut", 0); x.res = num(n, "res", 0);
                        x.hasCut = has(n, "cut"); x.hasRes = has(n, "res"); x.mute = flag(n, "mute", false); x.slide = flag(n, "slide", false);
                        list.push_back(x);
                    }
            }
        pr.patterns.push_back(std::move(pt));
    }
    for (auto& b : *P.getProperty("buses", juce::var()).getArray()) {
        Bus bu; bu.id = str(b, "id", ""); bu.name = str(b, "name", ""); bu.kind = str(b, "kind", "insert");
        bu.vol = num(b, "vol", 1); bu.pan = num(b, "pan", 0); bu.width = num(b, "width", 1);
        bu.mute = flag(b, "mute", false); bu.solo = flag(b, "solo", false); bu.mono = flag(b, "mono", false); bu.inv = flag(b, "inv", false); bu.toMaster = flag(b, "toMaster", true);
        bu.input = str(b, "input", ""); bu.arm = flag(b, "arm", false); bu.mon = flag(b, "mon", false); bu.stereo = flag(b, "stereo", false); bu.xfade = (int)num(b, "xfade", 0);
        if (auto* arr = b.getProperty("sends", juce::var()).getArray()) for (auto& s : *arr) bu.sends.push_back({ str(s, "to", ""), num(s, "amt", 0) });
        if (auto* arr = b.getProperty("fx", juce::var()).getArray())
            for (auto& f : *arr) {
                FxSlot fx; fx.id = str(f, "id", ""); fx.type = str(f, "type", ""); fx.on = flag(f, "on", true);
                if (auto* po = f.getProperty("p", juce::var()).getDynamicObject()) fx.p = po->getProperties();
                bu.fx.push_back(std::move(fx));
            }
        pr.buses.push_back(std::move(bu));
    }
    if (pr.buses.empty()) { Bus m; m.id = "master"; m.name = "Master"; m.kind = "master"; pr.buses.push_back(m); }
    songFromVar(pr, P.getProperty("song", juce::var()));
    if (auto* arr = P.getProperty("arrs", juce::var()).getArray()) for (auto& a : *arr) pr.arrs.push_back({ str(a, "id", newId()), str(a, "name", "Arrangement"), a.getProperty("song", juce::var()), a.getProperty("mixer", juce::var()) });
    pr.arrCur = str(P, "arrCur", ""); pr.arrMixer = flag(P, "arrMixer", false);
    pr.video = str(P, "video", ""); pr.videoOffset = num(P, "videoOffset", 0);
    if (auto* arr = P.getProperty("links", juce::var()).getArray()) for (auto& l : *arr) pr.links.push_back({ str(l, "id", newId()), str(l, "target", ""), (int)num(l, "ch", 0), (int)num(l, "cc", 0) });
    if (auto* arr = P.getProperty("mods", juce::var()).getArray()) for (auto& m : *arr) {
        Modulator md; md.id = str(m, "id", newId()); md.name = str(m, "name", "LFO"); md.kind = str(m, "kind", "lfo"); md.shape = str(m, "shape", "sine"); md.sync = str(m, "sync", "1/4");
        md.src = str(m, "src", ""); md.rate = num(m, "rate", 1); md.phase = num(m, "phase", 0); md.rel = num(m, "rel", 0.2); md.on = flag(m, "on", true);
        if (auto* ts = m.getProperty("targets", juce::var()).getArray()) for (auto& t : *ts) md.targets.push_back({ str(t, "target", ""), num(t, "amt", 0.3), num(t, "lo", 0), num(t, "hi", 1) });
        if (auto* st = m.getProperty("steps", juce::var()).getArray()) { md.steps.clear(); for (auto& s : *st) md.steps.push_back(juce::jlimit(0.0, 1.0, (double)s)); while (md.steps.size() < 16) md.steps.push_back(0.5); }
        pr.mods.push_back(std::move(md));
    }
    pr.rackGroup = str(P, "rackGroup", "");
    if (auto* arr = root.getProperty("samples", juce::var()).getArray())
        for (auto& s : *arr) {
            juce::MemoryOutputStream mo; juce::Base64::convertFromBase64(mo, s.getProperty("data", "").toString());
            const std::string id = str(s, "id", ""); pr.embedded->data[id] = mo.getMemoryBlock(); pr.embedded->names[id] = str(s, "name", id);
        }
    return pr;
}

Project loadProject(const juce::File& file) {
    if (!file.existsAsFile()) throw std::runtime_error("File not found: " + file.getFullPathName().toStdString());
    juce::var root;
    const juce::Result r = juce::JSON::parse(file.loadFileAsString(), root);
    if (r.failed()) throw std::runtime_error("Not a readable project file (" + r.getErrorMessage().toStdString() + ")");
    return parseProject(root);
}

int Project::songBars() const {
    double m = 0;
    for (auto& c : clips) m = std::max(m, c.start + c.len);
    for (auto& a : audio) m = std::max(m, a.start + a.len);
    for (auto& l : autos) for (auto& c : l.clips) m = std::max(m, c.start + c.len);
    return (int)std::ceil(m - 1e-6);
}
double AutoClip::at(double rel) const {
    if (pts.empty()) return 0; if (rel <= pts[0].t) return pts[0].v;
    for (size_t i = 1; i < pts.size(); i++) if (rel < pts[i].t) { const auto& a = pts[i - 1]; const auto& b = pts[i]; return a.v + (b.v - a.v) * (rel - a.t) / (b.t - a.t ? b.t - a.t : 1); }
    return pts.back().v;
}
void AutoClip::sortPts() { std::stable_sort(pts.begin(), pts.end(), [](const AutoPt& a, const AutoPt& b) { return a.t < b.t; }); }
bool AutoLane::valueAt(double tick, double bar, double& v) const {
    const AutoClip* in = nullptr; const AutoClip* before = nullptr; const AutoClip* first = nullptr; const double b = tick / bar;
    for (auto& c : clips) { if (c.mute) continue;
        if (b >= c.start && b < c.start + c.len) in = &c;   // the later one in the list is on top
        if (c.start + c.len <= b && (!before || c.start + c.len >= before->start + before->len)) before = &c;
        if (!first || c.start < first->start) first = &c; }
    if (in) { v = in->at(tick - in->start * bar); return true; }
    if (before) { v = before->at(before->len * bar); return true; }
    if (first) { v = first->at(0); return true; }
    return false;
}
AutoLane AutoLane::make(const std::string& target, double v, double bars) { AutoLane l; l.id = newId(); l.target = target; AutoClip c; c.id = newId(); c.len = std::max(1.0, bars); c.pts.push_back({ 0, v }); l.clips.push_back(c); return l; }
int Project::freeTrack(double a, double b) const {
    for (int t = 0; t < tracks; t++) { bool used = false;
        for (auto& c : clips) used |= c.track == t && c.start < b && c.start + c.len > a;
        for (auto& c : audio) used |= c.track == t && c.start < b && c.start + c.len > a;
        for (auto& l : autos) for (auto& c : l.clips) used |= c.track == t && c.start < b && c.start + c.len > a;
        if (!used) return t; }
    return tracks;
}
AutoLane& Project::addAutoLane(const std::string& target, double v) {
    AutoLane l = AutoLane::make(target, v, songBars()); auto& c = l.clips[0]; c.track = freeTrack(c.start, c.start + c.len); if (c.track >= tracks) tracks = c.track + 1;
    autos.push_back(l); return autos.back();
}
AutoClip* AutoLane::clipAt(double b) { AutoClip* r = nullptr; for (auto& c : clips) if (!c.mute && b >= c.start && b < c.start + c.len) r = &c; return r; }
const Pattern* Project::pattern(const std::string& id) const { for (auto& p : patterns) if (p.id == id) return &p; return nullptr; }
const Bus* Project::findBus(const std::string& id) const { for (auto& b : buses) if (b.id == id) return &b; return nullptr; }
const Channel* Project::findChannel(const std::string& id) const { for (auto& c : channels) if (c.id == id) return &c; return nullptr; }

}   // namespace us

// --- writing -------------------------------------------------------------------------------------------------------
namespace us {

std::string newId() {   // 8 base-36 characters, like util.js uid()
    static juce::Random r(juce::Time::currentTimeMillis());
    const char* d = "0123456789abcdefghijklmnopqrstuvwxyz"; std::string s;
    for (int i = 0; i < 8; i++) s += d[r.nextInt(36)];
    return s;
}

namespace {
juce::var clone(const juce::var& v) { return v.isVoid() || v.isUndefined() ? juce::var() : juce::JSON::parse(juce::JSON::toString(v)); }
juce::DynamicObject* objOf(juce::var& v) { if (!v.getDynamicObject()) v = juce::var(new juce::DynamicObject()); return v.getDynamicObject(); }
// the item of an array with this id, cloned, or a new object
juce::var byId(const juce::var& arr, const std::string& id) {
    if (auto* a = arr.getArray()) for (auto& x : *a) if (x.getProperty("id", "").toString().toStdString() == id) return clone(x);
    return juce::var(new juce::DynamicObject());
}
juce::var S(const std::string& s) { return juce::var(juce::String(s)); }
juce::var envVar(juce::var base, const EnvP& e) { auto* o = objOf(base); o->setProperty("a", e.a); o->setProperty("d", e.d); o->setProperty("s", e.s); o->setProperty("r", e.r); return base; }

juce::var synthVar(const SynthP& s, juce::var base) {
    auto* o = objOf(base);
    juce::Array<juce::var> osc; juce::var oldOsc = base.getProperty("osc", juce::var());
    for (int i = 0; i < 3; i++) {
        juce::var x = oldOsc.getArray() && i < oldOsc.getArray()->size() ? clone((*oldOsc.getArray())[i]) : juce::var(new juce::DynamicObject());
        auto* xo = objOf(x); const OscP& O = s.osc[i];
        xo->setProperty("on", O.on); xo->setProperty("wave", S(O.wave)); xo->setProperty("wave2", S(O.wave2)); xo->setProperty("oct", O.oct); xo->setProperty("semi", O.semi);
        xo->setProperty("fine", O.fine); xo->setProperty("level", O.level); xo->setProperty("morph", O.morph); xo->setProperty("pan", O.pan);
        osc.add(x);
    }
    o->setProperty("osc", osc);
    o->setProperty("uni", s.uni); o->setProperty("detune", s.detune); o->setProperty("spread", s.spread); o->setProperty("drift", s.drift); o->setProperty("sub", s.sub);
    o->setProperty("subWave", S(s.subWave)); o->setProperty("subOct", s.subOct); o->setProperty("noise", s.noise); o->setProperty("noiseTone", s.noiseTone); o->setProperty("fm", s.fm); o->setProperty("ring", s.ring);
    if (s.pm.type != "off" || o->hasProperty("model")) { juce::var m(new juce::DynamicObject()); auto* mo = m.getDynamicObject(); mo->setProperty("type", S(s.pm.type)); mo->setProperty("mat", S(s.pm.mat));
        mo->setProperty("decay", s.pm.decay); mo->setProperty("bright", s.pm.bright); mo->setProperty("pos", s.pm.pos); mo->setProperty("hard", s.pm.hard); mo->setProperty("level", s.pm.level); o->setProperty("model", m); }
    auto filt = [&](const char* k, const FilterP& f) { juce::var v = clone(base.getProperty(k, juce::var())); auto* fo = objOf(v); fo->setProperty("on", f.on); fo->setProperty("type", S(f.type)); fo->setProperty("cutoff", f.cutoff); fo->setProperty("q", f.q); fo->setProperty("env", f.env); fo->setProperty("key", f.key); if (!std::strcmp(k, "filter")) fo->setProperty("drive", f.drive); o->setProperty(k, v); };
    filt("filter", s.f1); filt("filter2", s.f2); o->setProperty("froute", S(s.froute));
    juce::var sh(new juce::DynamicObject()); sh.getDynamicObject()->setProperty("type", S(s.shaperType)); sh.getDynamicObject()->setProperty("amt", s.shaperAmt); o->setProperty("shaper", sh);
    o->setProperty("aenv", envVar(clone(base.getProperty("aenv", juce::var())), s.aenv)); o->setProperty("fenv", envVar(clone(base.getProperty("fenv", juce::var())), s.fenv));
    o->setProperty("menv", envVar(clone(base.getProperty("menv", juce::var())), s.menv)); o->setProperty("menv2", envVar(clone(base.getProperty("menv2", juce::var())), s.menv2));
    juce::Array<juce::var> lfo; for (auto& l : s.lfo) { juce::var v(new juce::DynamicObject()); auto* lo = v.getDynamicObject(); lo->setProperty("wave", S(l.wave)); lo->setProperty("rate", l.rate); lo->setProperty("sync", l.sync); lo->setProperty("fade", l.fade); lfo.add(v); }
    o->setProperty("lfo", lfo);
    juce::Array<juce::var> mod; for (auto& m : s.mod) { juce::var v(new juce::DynamicObject()); auto* mo = v.getDynamicObject(); mo->setProperty("src", S(m.src)); mo->setProperty("dst", S(m.dst)); mo->setProperty("amt", m.amt); mod.add(v); }
    o->setProperty("mod", mod);
    juce::Array<juce::var> mac; for (double m : s.macro) mac.add(m); o->setProperty("macro", mac);
    o->setProperty("mode", S(s.mode)); o->setProperty("glide", s.glide); o->setProperty("voices", s.voices); o->setProperty("vel", s.vel); o->setProperty("gain", s.gain); o->setProperty("bendRange", s.bendRange);
    return base;
}
}   // namespace

juce::var mixerToVar(const Project& p) {
    auto* o = new juce::DynamicObject();
    for (auto& b : p.buses) {
        auto* bo = new juce::DynamicObject(); bo->setProperty("vol", b.vol); bo->setProperty("pan", b.pan); bo->setProperty("width", b.width); bo->setProperty("mute", b.mute); bo->setProperty("solo", b.solo);
        bo->setProperty("inv", b.inv); bo->setProperty("mono", b.mono); bo->setProperty("toMaster", b.toMaster); bo->setProperty("xfade", b.xfade);
        auto* so = new juce::DynamicObject(); for (auto& s : b.sends) so->setProperty(juce::Identifier(s.to), s.amt); bo->setProperty("sends", juce::var(so));
        auto* fo = new juce::DynamicObject(); for (auto& f : b.fx) { auto* x = new juce::DynamicObject(); x->setProperty("on", f.on); auto* po = new juce::DynamicObject(); for (auto& nv : f.p) po->setProperty(nv.name, nv.value); x->setProperty("p", juce::var(po)); fo->setProperty(juce::Identifier(f.id), juce::var(x)); }
        bo->setProperty("fx", juce::var(fo)); o->setProperty(juce::Identifier(b.id), juce::var(bo));
    }
    return juce::var(o);
}
void mixerFromVar(Project& p, const juce::var& mix) {
    if (!mix.isObject()) return;
    for (auto& b : p.buses) {
        const juce::var bo = mix.getProperty(juce::Identifier(b.id), juce::var()); if (!bo.isObject()) continue;
        b.vol = num(bo, "vol", b.vol); b.pan = num(bo, "pan", b.pan); b.width = num(bo, "width", b.width); b.mute = flag(bo, "mute", b.mute); b.solo = flag(bo, "solo", b.solo);
        b.inv = flag(bo, "inv", b.inv); b.mono = flag(bo, "mono", b.mono); b.toMaster = flag(bo, "toMaster", b.toMaster); b.xfade = (int)num(bo, "xfade", b.xfade);
        const juce::var so = bo.getProperty("sends", juce::var()); for (auto& s : b.sends) s.amt = num(so, s.to.c_str(), s.amt);
        const juce::var fo = bo.getProperty("fx", juce::var());
        for (auto& f : b.fx) { const juce::var x = fo.getProperty(juce::Identifier(f.id), juce::var()); if (!x.isObject()) continue; f.on = flag(x, "on", f.on); if (auto* po = x.getProperty("p", juce::var()).getDynamicObject()) for (auto& nv : po->getProperties()) f.p.set(nv.name, nv.value); }
    }
}
juce::var songToVar(const Project& p) {
    juce::var song = clone(p.raw.getProperty("song", juce::var())); auto* so = objOf(song);
    so->setProperty("tracks", p.tracks);
    const juce::var oldClips = song.getProperty("clips", juce::var()), oldAudio = song.getProperty("audio", juce::var());
    juce::Array<juce::var> clips;
    for (auto& c : p.clips) { juce::var v = byId(oldClips, c.id); auto* co = v.getDynamicObject(); co->setProperty("id", S(c.id)); co->setProperty("pat", S(c.pat)); co->setProperty("track", c.track); co->setProperty("track", c.track); co->setProperty("start", c.start); co->setProperty("len", c.len);
        if (c.off != 0) co->setProperty("off", c.off); else co->removeProperty("off"); if (c.mute) co->setProperty("mute", true); else co->removeProperty("mute"); if (!c.color.empty()) co->setProperty("color", S(c.color)); else co->removeProperty("color"); if (!c.group.empty()) co->setProperty("group", S(c.group)); else co->removeProperty("group"); clips.add(v); }
    so->setProperty("clips", clips);
    juce::Array<juce::var> audio;
    for (auto& a : p.audio) { juce::var v = byId(oldAudio, a.id); auto* ao = v.getDynamicObject(); ao->setProperty("id", S(a.id)); ao->setProperty("sample", S(a.sample)); ao->setProperty("name", S(a.name)); ao->setProperty("track", a.track);
        ao->setProperty("start", a.start); ao->setProperty("len", a.len); ao->setProperty("off", a.off); ao->setProperty("bus", S(a.bus)); ao->setProperty("gain", a.gain); ao->setProperty("bpm", a.bpm); ao->setProperty("stretch", a.stretch); ao->setProperty("mute", a.mute);
        if (!a.color.empty()) ao->setProperty("color", S(a.color)); else ao->removeProperty("color"); if (!a.group.empty()) ao->setProperty("group", S(a.group)); else ao->removeProperty("group"); audio.add(v); }
    so->setProperty("audio", audio);
    juce::Array<juce::var> autos;
    for (auto& l : p.autos) { juce::var v(new juce::DynamicObject()); v.getDynamicObject()->setProperty("id", S(l.id.empty() ? newId() : l.id)); v.getDynamicObject()->setProperty("target", S(l.target)); juce::Array<juce::var> pts;
        juce::ignoreUnused(pts); juce::Array<juce::var> cl;
        for (auto& c : l.clips) { juce::var cv(new juce::DynamicObject()); auto* co = cv.getDynamicObject(); co->setProperty("id", S(c.id)); co->setProperty("start", c.start); co->setProperty("len", c.len);
            if (c.mute) co->setProperty("mute", true); if (!c.color.empty()) co->setProperty("color", S(c.color)); juce::Array<juce::var> ps;
            for (auto& q : c.pts) { juce::var pv(new juce::DynamicObject()); pv.getDynamicObject()->setProperty("t", q.t); pv.getDynamicObject()->setProperty("v", q.v); ps.add(pv); }
            co->setProperty("pts", ps); cl.add(cv); }
        v.getDynamicObject()->setProperty("clips", cl); autos.add(v); }
    so->setProperty("auto", autos);
    juce::Array<juce::var> marks; for (auto& m : p.markers) { juce::var v(new juce::DynamicObject()); v.getDynamicObject()->setProperty("id", S(m.id)); v.getDynamicObject()->setProperty("name", S(m.name)); v.getDynamicObject()->setProperty("t", m.t); marks.add(v); }
    so->setProperty("markers", marks);
    return song;
}

juce::var projectToVar(const Project& p) {
    juce::var P = clone(p.raw); auto* o = objOf(P);
    o->setProperty("v", 1); o->setProperty("name", S(p.name)); o->setProperty("bpm", p.bpm); o->setProperty("swing", p.swing); o->setProperty("swingDiv", p.swingDiv);
    if (p.masterPitch != 0 || o->hasProperty("masterPitch")) o->setProperty("masterPitch", p.masterPitch);
    if (p.xfader != 0.5 || o->hasProperty("xfader")) o->setProperty("xfader", p.xfader);
    juce::var key(new juce::DynamicObject()); key.getDynamicObject()->setProperty("root", p.keyRoot); key.getDynamicObject()->setProperty("scale", S(p.keyScale)); o->setProperty("key", key);
    juce::var sig(new juce::DynamicObject()); sig.getDynamicObject()->setProperty("n", p.sigN); sig.getDynamicObject()->setProperty("d", p.sigD); o->setProperty("sig", sig);
    const juce::var oldCh = p.raw.getProperty("channels", juce::var()), oldPat = p.raw.getProperty("patterns", juce::var()), oldBus = p.raw.getProperty("buses", juce::var());
    juce::Array<juce::var> chans;
    for (auto& c : p.channels) {
        juce::var v = byId(oldCh, c.id); auto* co = v.getDynamicObject();
        co->setProperty("id", S(c.id)); co->setProperty("name", S(c.name)); co->setProperty("type", S(c.type)); co->setProperty("color", S(c.color));
        co->setProperty("vol", c.vol); co->setProperty("pan", c.pan); co->setProperty("mute", c.mute); co->setProperty("solo", c.solo); co->setProperty("bus", S(c.bus));
        co->setProperty("root", c.root); co->setProperty("sample", S(c.sample)); co->setProperty("tune", c.tune); co->setProperty("fine", c.fine); co->setProperty("start", c.start);
        co->setProperty("att", c.att); co->setProperty("rel", c.rel); co->setProperty("gate", c.gate); co->setProperty("rev", c.rev); co->setProperty("cut", c.cut); co->setProperty("choke", c.choke);
        co->setProperty("synth", c.synth ? synthVar(*c.synth, clone(v.getProperty("synth", juce::var()))) : juce::var());
        if (c.gran.on || co->hasProperty("gran")) { juce::var g(new juce::DynamicObject()); auto* go = g.getDynamicObject(); const auto& G = c.gran;
            go->setProperty("on", G.on); go->setProperty("pos", G.pos); go->setProperty("scan", G.scan); go->setProperty("size", G.size); go->setProperty("density", G.density);
            go->setProperty("jitter", G.jitter); go->setProperty("spray", G.spray); go->setProperty("spread", G.spread); go->setProperty("rev", G.rev); co->setProperty("gran", g); }
        if (c.arp.on || co->hasProperty("arp")) { juce::var g(new juce::DynamicObject()); auto* go = g.getDynamicObject(); const auto& A = c.arp;
            go->setProperty("on", A.on); go->setProperty("mode", S(A.mode)); go->setProperty("rate", S(A.rate)); go->setProperty("oct", A.oct); go->setProperty("gate", A.gate);
            go->setProperty("steps", A.steps); go->setProperty("len", A.len); co->setProperty("arp", g); }
        if (c.xf.on || co->hasProperty("xf")) { juce::var g(new juce::DynamicObject()); auto* go = g.getDynamicObject(); const auto& X = c.xf;
            go->setProperty("on", X.on); go->setProperty("transpose", X.transpose); go->setProperty("lo", X.lo); go->setProperty("hi", X.hi);
            go->setProperty("velScale", X.velScale); go->setProperty("velCurve", X.velCurve); go->setProperty("velFixed", X.velFixed); co->setProperty("xf", g); }
        if (c.slice || !c.slices.empty() || co->hasProperty("slices")) { co->setProperty("slice", c.slice); juce::Array<juce::var> sl; for (double v : c.slices) sl.add(v); co->setProperty("slices", sl); }
        if (!c.zones.empty() || co->hasProperty("zones")) { juce::Array<juce::var> zs; for (auto& Z : c.zones) { juce::var z(new juce::DynamicObject()); auto* zo = z.getDynamicObject();
                zo->setProperty("sample", S(Z.sample)); zo->setProperty("lo", Z.lo); zo->setProperty("hi", Z.hi); zo->setProperty("root", Z.root); zo->setProperty("vlo", Z.vlo); zo->setProperty("vhi", Z.vhi); zo->setProperty("gain", Z.gain); zs.add(z); }
            co->setProperty("zones", zs); }
        if (c.type == "engine") { juce::var iv(new juce::DynamicObject()); iv.getDynamicObject()->setProperty("type", S(c.inst.type)); juce::var pv(new juce::DynamicObject()); for (auto& kv : c.inst.p) pv.getDynamicObject()->setProperty(kv.name, kv.value); iv.getDynamicObject()->setProperty("p", pv); co->setProperty("inst", iv); }
        if (!c.plug.isVoid()) co->setProperty("plug", c.plug);
        if (!c.group.empty()) co->setProperty("group", S(c.group)); else co->removeProperty("group");
        chans.add(v);
    }
    o->setProperty("channels", chans);
    juce::Array<juce::var> pats;
    for (auto& pt : p.patterns) {
        juce::var v = byId(oldPat, pt.id); auto* po = v.getDynamicObject();
        po->setProperty("id", S(pt.id)); po->setProperty("name", S(pt.name)); po->setProperty("bars", pt.bars); if (!pt.color.empty()) po->setProperty("color", S(pt.color));
        const juce::var oldNotes = v.getProperty("notes", juce::var()); juce::var notes(new juce::DynamicObject());
        for (auto& [cid, list] : pt.notes) {
            const juce::var oldList = oldNotes.getProperty(juce::Identifier(cid), juce::var()); juce::Array<juce::var> arr;
            for (auto& n : list) {
                juce::var nv = byId(oldList, n.id); auto* no = nv.getDynamicObject();
                no->setProperty("id", S(n.id)); no->setProperty("t", n.t); no->setProperty("d", n.d); no->setProperty("n", n.n); no->setProperty("v", n.v);
                auto opt = [&](const char* k, double val, bool keep) { if (val != 0 || keep) no->setProperty(k, val); else no->removeProperty(k); };
                opt("pan", n.pan, false); opt("fine", n.fine, false); opt("rel", n.rel, false); opt("cut", n.cut, n.hasCut); opt("res", n.res, n.hasRes);
                if (n.mute) no->setProperty("mute", true); else no->removeProperty("mute");
                if (n.slide) no->setProperty("slide", true); else no->removeProperty("slide");
                arr.add(nv);
            }
            notes.getDynamicObject()->setProperty(juce::Identifier(cid), arr);
        }
        po->setProperty("notes", notes);
        if (pt.loop.on || pt.loop.b > pt.loop.a) { juce::var lp(new juce::DynamicObject()); lp.getDynamicObject()->setProperty("on", pt.loop.on); lp.getDynamicObject()->setProperty("a", pt.loop.a); lp.getDynamicObject()->setProperty("b", pt.loop.b); po->setProperty("loop", lp); }
        pats.add(v);
    }
    o->setProperty("patterns", pats);
    juce::Array<juce::var> buses;
    for (auto& b : p.buses) {
        juce::var v = byId(oldBus, b.id); auto* bo = v.getDynamicObject();
        bo->setProperty("id", S(b.id)); bo->setProperty("name", S(b.name)); bo->setProperty("kind", S(b.kind)); bo->setProperty("vol", b.vol); bo->setProperty("pan", b.pan); bo->setProperty("width", b.width);
        bo->setProperty("mute", b.mute); bo->setProperty("solo", b.solo); bo->setProperty("mono", b.mono); bo->setProperty("inv", b.inv); bo->setProperty("toMaster", b.toMaster);
        juce::Array<juce::var> sends; for (auto& s : b.sends) { juce::var sv(new juce::DynamicObject()); sv.getDynamicObject()->setProperty("to", S(s.to)); sv.getDynamicObject()->setProperty("amt", s.amt); sends.add(sv); }
        bo->setProperty("sends", sends);
        bo->setProperty("input", S(b.input)); bo->setProperty("arm", b.arm); bo->setProperty("mon", b.mon); bo->setProperty("stereo", b.stereo); if (b.xfade) bo->setProperty("xfade", b.xfade);
        const juce::var oldFx = v.getProperty("fx", juce::var()); juce::Array<juce::var> fx;
        for (auto& f : b.fx) {
            juce::var fv = byId(oldFx, f.id); auto* fo = fv.getDynamicObject();
            fo->setProperty("id", S(f.id)); fo->setProperty("type", S(f.type)); fo->setProperty("on", f.on);
            juce::var pv(new juce::DynamicObject()); for (auto& kv : f.p) pv.getDynamicObject()->setProperty(kv.name, kv.value); fo->setProperty("p", pv);
            fx.add(fv);
        }
        bo->setProperty("fx", fx);
        buses.add(v);
    }
    o->setProperty("buses", buses);
    o->setProperty("song", songToVar(p));
    juce::Array<juce::var> arrs; for (auto& a : p.arrs) { juce::var v(new juce::DynamicObject()); v.getDynamicObject()->setProperty("id", S(a.id)); v.getDynamicObject()->setProperty("name", S(a.name)); if (!a.song.isVoid() && a.id != p.arrCur) v.getDynamicObject()->setProperty("song", a.song);
        if (!a.mixer.isVoid() && a.id != p.arrCur) v.getDynamicObject()->setProperty("mixer", a.mixer); arrs.add(v); }
    if (!p.arrs.empty()) { o->setProperty("arrs", arrs); o->setProperty("arrCur", S(p.arrCur)); }
    if (p.arrMixer) o->setProperty("arrMixer", true); else o->removeProperty("arrMixer");
    if (!p.video.empty()) { o->setProperty("video", S(p.video)); o->setProperty("videoOffset", p.videoOffset); } else { o->removeProperty("video"); o->removeProperty("videoOffset"); }
    juce::Array<juce::var> links; for (auto& l : p.links) { juce::var v(new juce::DynamicObject()); auto* lo = v.getDynamicObject(); lo->setProperty("id", S(l.id)); lo->setProperty("target", S(l.target)); lo->setProperty("ch", l.ch); lo->setProperty("cc", l.cc); links.add(v); }
    o->setProperty("links", links);
    juce::Array<juce::var> mods; for (auto& m : p.mods) { juce::var v(new juce::DynamicObject()); auto* mo = v.getDynamicObject();
        mo->setProperty("id", S(m.id)); mo->setProperty("name", S(m.name)); mo->setProperty("kind", S(m.kind)); mo->setProperty("shape", S(m.shape)); mo->setProperty("sync", S(m.sync));
        mo->setProperty("src", S(m.src)); mo->setProperty("rate", m.rate); mo->setProperty("phase", m.phase); mo->setProperty("rel", m.rel); mo->setProperty("on", m.on);
        juce::Array<juce::var> ts; for (auto& t : m.targets) { juce::var tv(new juce::DynamicObject()); auto* to = tv.getDynamicObject(); to->setProperty("target", S(t.target)); to->setProperty("amt", t.amt); to->setProperty("lo", t.lo); to->setProperty("hi", t.hi); ts.add(tv); }
        mo->setProperty("targets", ts);
        if (m.kind == "steps") { juce::Array<juce::var> st; for (double s : m.steps) st.add(s); mo->setProperty("steps", st); }
        mods.add(v); }
    if (mods.isEmpty()) o->removeProperty("mods"); else o->setProperty("mods", mods);
    if (!p.rackGroup.empty()) o->setProperty("rackGroup", S(p.rackGroup)); else o->removeProperty("rackGroup");
    return P;
}

void saveProject(const Project& p, const juce::File& file) {
    juce::var root(new juce::DynamicObject()); auto* r = root.getDynamicObject();
    r->setProperty("app", "undae-sonicae"); r->setProperty("project", projectToVar(p));
    juce::Array<juce::var> smp;
    for (auto& [id, bytes] : p.embedded->data) { juce::var s(new juce::DynamicObject()); s.getDynamicObject()->setProperty("id", S(id)); s.getDynamicObject()->setProperty("name", S(p.embedded->names.count(id) ? p.embedded->names.at(id) : id)); s.getDynamicObject()->setProperty("data", juce::Base64::toBase64(bytes.getData(), bytes.getSize())); smp.add(s); }
    r->setProperty("samples", smp);
    juce::TemporaryFile tmp(file);
    if (!tmp.getFile().replaceWithText(juce::JSON::toString(root, true)) || !tmp.overwriteTargetFileWithTemporary()) throw std::runtime_error("Could not write " + file.getFullPathName().toStdString());
}

}   // namespace us
