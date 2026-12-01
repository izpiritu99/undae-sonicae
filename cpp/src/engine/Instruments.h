// Built-in instruments beyond the synth and the sampler (channel type "engine"): each one a voice type with its own
// sound-making idea, its settings in Channel::inst (type + named values, like an effect slot):
//   chaos  - Attractor: oscillators that are chaotic systems (Rossler, Lorenz, a driven Duffing spring) with AM and FM
// (more are added below as they are built). Voices are made on the audio thread: no file reading or heavy analysis here.
#pragma once
#include "Voices.h"

namespace us {

std::unique_ptr<Voice> makeEngineVoice(const Channel& C, const SampleBank* bank, int note, double vel, double t, double dur, const NoteOpts& o, double sr);

}   // namespace us
