// Source / destination (three- and four-point) editing of audio clips, kept free of the window so it can be tested.
// A source is a take (sample) with in and out points in take seconds; the destination is a track and an in point (3-point:
// the source at its own speed) or an in and out point (4-point: the source stretched to fit), in bars. Audio already on
// the destination track is trimmed or split around the new clip (overwrite); pattern clips stay.
#pragma once
#include <juce_core/juce_core.h>
#include "engine/Project.h"

namespace ui {

struct EditSource { std::string sample, name, bus = "master"; double in = 0, out = 0; int track = 0; };

inline double clipRatio(const us::Project& p, const us::AudioClip& a) { return !a.stretch || !a.bpm ? 1.0 : juce::jlimit(0.25, 4.0, a.bpm / p.bpm); }

// returns "" or why not; d1 < 0: 3-point (the length follows the source)
inline std::string placeSource(us::Project& p, const EditSource& s, double d0, double d1) {
    const double srcSec = s.out - s.in, barSec = p.bar() * p.secondsPerTick(); if (s.sample.empty() || srcSec <= 0.001) return "The source is empty: set its in before its out";
    double bpm = 0; bool stretch = false;
    if (d1 >= 0) { const double r = (d1 - d0) * barSec / srcSec; if (r < 0.25 || r > 4) return "That would stretch the source more than 4x either way"; bpm = p.bpm * r; stretch = std::abs(r - 1) > 0.002; }
    else d1 = d0 + srcSec / barSec;
    std::vector<us::AudioClip> keep;
    for (auto& a : p.audio) {
        const double a0 = a.start, a1 = a.start + a.len;
        if (a.track != s.track || a1 <= d0 || a0 >= d1) { keep.push_back(a); continue; }
        if (a0 < d0) { auto left = a; left.len = d0 - a0; keep.push_back(left); }
        if (a1 > d1) { auto right = a; right.id = us::newId(); right.off = a.off + (d1 - a0) * barSec / clipRatio(p, a); right.start = d1; right.len = a1 - d1; keep.push_back(right); }
    }
    p.audio = keep;
    us::AudioClip c; c.id = us::newId(); c.sample = s.sample; c.name = s.name; c.bus = s.bus; c.track = s.track; c.start = d0; c.len = d1 - d0; c.off = s.in; c.stretch = stretch; c.bpm = stretch ? bpm : 0;
    p.audio.push_back(c); if (s.track >= p.tracks) p.tracks = s.track + 1;
    return {};
}

}   // namespace ui
