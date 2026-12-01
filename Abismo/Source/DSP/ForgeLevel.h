#pragma once
// Loudness of one FORGE voice (K-weighted momentary maximum of one hit at velocity .8, as the DRUMS levels are
// measured) and the LEVEL that puts it on target. The generator calls it after drawing a sound, so that a new
// kick is as loud as the snare you had, and Tools/calibrate_forge_presets.py uses it for the factory kits.
// Portable (no JUCE).
#include "ChainDyn.h"
#include "ForgeEngine.h"

namespace inverso_abismo::forge {

constexpr double targetLufs = -20.0;   // with OUTPUT at 0 dB

struct Measure { double lufs = -120.0, peak = 0.0; };

// voice: 0 kick, 1 snare, 2 closed hat, 3 open hat
inline Measure measure(const Values& values, int voice, double sampleRate = 48000.0) {
 Values v = values;
 v[P::Variation] = 0.f;
 v[P::Output] = 0.f;
 v[P::KPan] = v[P::SPan] = v[P::HPan] = 0.f;
 Engine e; e.setValues(v); e.prepare(sampleRate);
 e.trigger(voice, .8f);
 chain::Loudness loud; loud.prepare(sampleRate);
 Measure m;
 const int total = static_cast<int>(sampleRate * 1.5);
 float l[256], r[256];
 for (int done = 0; done < total; done += 256) {
  e.render(l, r, 256);
  for (int i = 0; i < 256; ++i) {
   loud.process(l[i], r[i]);
   m.lufs = std::max(m.lufs, loud.momentaryLufs());
   m.peak = std::max({m.peak, static_cast<double>(std::abs(l[i])), static_cast<double>(std::abs(r[i]))});
  }
 }
 return m;
}

inline int levelParam(int voice) {
 switch (voice) { case 0: return P::KLevel; case 1: return P::SLevel; case 2: return P::HClosedLevel; default: return P::HOpenLevel; }
}

// Moves the voice's LEVEL until a hit measures at the target (or the level runs out of range, or the hit would pass
// 0.9 of full scale).
inline void levelVoice(Values& v, int voice, double target = targetLufs) {
 const int p = levelParam(voice);
 const auto& spec = specs()[static_cast<std::size_t>(p)];
 v[static_cast<std::size_t>(p)] = 0.f;
 for (int pass = 0; pass < 3; ++pass) {
  const auto m = measure(v, voice);
  double delta = target - m.lufs;
  if (m.peak > 0.0) delta = std::min(delta, 20.0 * std::log10(.9 / m.peak));   // peak: 0.9 of full scale at most
  v[static_cast<std::size_t>(p)] = std::clamp(static_cast<float>(v[static_cast<std::size_t>(p)] + delta), spec.min, spec.max);
  if (std::abs(delta) < .15) break;
 }
}

} // namespace inverso_abismo::forge
