#pragma once
// One hit of one voice rendered on its own: for the plugin's pictures and for EXPORT (WAV files of the sounds you made).
// Portable (no JUCE).
#include "ForgeEngine.h"
#include <vector>

namespace inverso_abismo::forge {

struct Hit { std::vector<float> l, r; };

// voice: 0 kick, 1 snare, 2 closed hat, 3 open hat. A full-velocity hit, no variation, until it falls under -80 dBFS
// (or `maxSeconds`), with the settings as they are (pan and OUTPUT included unless `dry`).
inline Hit renderHit(Values v, int voice, double sampleRate, double maxSeconds = 6.0, bool dry = false) {
 v[P::Variation] = 0.f;
 if (dry) { v[P::KPan] = v[P::SPan] = v[P::HPan] = 0.f; }
 Engine e; e.setValues(v); e.prepare(sampleRate);
 e.trigger(voice, 1.f);
 Hit h;
 const int total = static_cast<int>(sampleRate * maxSeconds);
 float l[256], r[256];
 for (int done = 0; done < total && (done == 0 || e.activeVoices() > 0); done += 256) {
  e.render(l, r, 256);
  h.l.insert(h.l.end(), l, l + 256);
  h.r.insert(h.r.end(), r, r + 256);
 }
 std::size_t end = h.l.size();
 while (end > 1 && std::abs(h.l[end - 1]) < 1e-4f && std::abs(h.r[end - 1]) < 1e-4f) --end;
 h.l.resize(end); h.r.resize(end);
 return h;
}

} // namespace inverso_abismo::forge
