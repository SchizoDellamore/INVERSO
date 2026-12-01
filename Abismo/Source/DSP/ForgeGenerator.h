#pragma once
// FORGE's generator: draws a new kick, snare or hat inside a style, or nudges the one you have. Only the parameters
// that shape the sound change (never level, pan or the global settings), and only for the voices you ask for.
// The same seed gives the same sound. Portable (no JUCE).
#include "ForgeParams.h"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace inverso_abismo::forge::gen {

enum Voice { KickVoice = 0, SnareVoice = 1, HatVoice = 2 };

struct Range { int param; float lo, hi; };

class Random {
public:
 explicit Random(std::uint32_t seed) : s(seed * 2654435761u + 0x9E3779B9u) { for (int i = 0; i < 4; ++i) next(); }
 float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(s >> 8) * (1.f / 16777216.f); }   // 0..1
private:
 std::uint32_t s;
};

inline const char* styleNames(int voice) {
 switch (voice) {
  case KickVoice: return "Any|808 Deep|Punchy|Tight|Boomy|Click|Lo-fi|Hard";
  case SnareVoice: return "Any|Tight|Fat|Crack|Tonal|Noisy|Lo-fi|Electro";
  default: return "Any|Tight|Sizzle|Dark|Bright|Metallic|Lo-fi|Open wash";
 }
}
constexpr int numStyles = 8;

// The parameters a voice's generator owns.
inline std::vector<int> voiceParams(int voice) {
 using namespace P;
 std::vector<int> r;
 auto span = [&](int a, int b) { for (int i = a; i <= b; ++i) r.push_back(i); };
 if (voice == KickVoice) span(KTune, KTone);
 else if (voice == SnareVoice) span(STune, STone);
 else span(HTune, HTone);
 return r;
}

// What "any style" may draw, per voice.
inline std::vector<Range> baseRanges(int voice) {
 using namespace P;
 if (voice == KickVoice)
  return {{KTune,36,80},{KSweep,8,48},{KSweepTime,10,120},{KBody,0,70},{KDecay,150,1400},{KPunch,0,90},{KClick,0,70},{KClickTone,1500,7000},
          {KDriveType,0,2},{KDrive,0,60},{KTone,3000,22000}};
 if (voice == SnareVoice)
  return {{STune,150,320},{SDrop,2,20},{SDropTime,8,60},{SBody,30,95},{SBodyDecay,60,300},{SOvertone,0,70},{SRatio,1.3f,2.8f},{SNoise,40,95},
          {SNoiseDecay,90,400},{SNoiseColor,2000,8000},{SNoiseBand,0,60},{SSnap,0,70},{SDriveType,0,2},{SDrive,0,50},{STone,5000,22000}};
 return {{HTune,150,420},{HMetal,30,100},{HFreq,5000,13000},{HQ,5,60},{HHighpass,3000,9000},{HClosedDecay,20,90},{HOpenDecay,250,900},
         {HShape,0,80},{HRing,0,60},{HDrive,0,40},{HTone,8000,22000}};
}

// The ranges a style narrows (the rest keep the base ranges).
inline std::vector<Range> styleRanges(int voice, int style) {
 using namespace P;
 if (voice == KickVoice) switch (style) {
  case 1: return {{KTune,36,46},{KSweep,10,26},{KSweepTime,60,160},{KBody,0,15},{KDecay,900,2200},{KPunch,0,35},{KClick,0,15},{KDrive,0,35},{KTone,3000,9000}};
  case 2: return {{KTune,50,66},{KSweep,28,48},{KSweepTime,18,45},{KBody,10,50},{KDecay,200,420},{KPunch,60,100},{KClick,35,75},{KDrive,15,55}};
  case 3: return {{KTune,52,72},{KSweep,26,48},{KSweepTime,10,28},{KBody,10,60},{KDecay,110,260},{KPunch,50,100},{KClick,30,70},{KDrive,10,50}};
  case 4: return {{KTune,40,56},{KSweep,14,30},{KSweepTime,50,110},{KBody,0,30},{KDecay,700,1600},{KPunch,10,50},{KClick,0,25},{KDrive,20,60},{KTone,4000,12000}};
  case 5: return {{KTune,50,70},{KSweep,32,56},{KSweepTime,10,30},{KBody,20,70},{KDecay,120,320},{KPunch,70,100},{KClick,65,100},{KClickTone,4000,9000},{KDrive,20,60}};
  case 6: return {{KTune,46,70},{KSweep,20,38},{KSweepTime,30,80},{KBody,15,60},{KDecay,200,500},{KClick,5,35},{KDrive,45,85},{KTone,2500,6500}};
  case 7: return {{KTune,44,64},{KSweep,32,60},{KSweepTime,16,50},{KBody,40,100},{KDecay,250,700},{KPunch,60,100},{KClick,50,90},{KDriveType,1,2},{KDrive,60,100}};
  default: return {};
 }
 if (voice == SnareVoice) switch (style) {
  case 1: return {{STune,210,320},{SBody,35,70},{SBodyDecay,50,110},{SNoise,60,90},{SNoiseDecay,70,150},{SNoiseColor,4500,9000},{SSnap,30,70}};
  case 2: return {{STune,150,200},{SDrop,3,10},{SBody,75,100},{SBodyDecay,160,300},{SNoise,50,85},{SNoiseDecay,200,420},{SNoiseColor,2500,5000},{SDrive,10,40}};
  case 3: return {{STune,200,280},{SBody,40,80},{SBodyDecay,80,160},{SNoise,70,100},{SNoiseDecay,120,260},{SNoiseColor,5000,10000},{SSnap,60,100},{SNoiseBand,20,60}};
  case 4: return {{STune,160,240},{SDrop,6,16},{SDropTime,25,80},{SBody,80,100},{SBodyDecay,140,320},{SOvertone,40,90},{SRatio,1.4f,2.2f},{SNoise,10,45},{SSnap,0,25}};
  case 5: return {{STune,200,300},{SBody,15,50},{SNoise,85,100},{SNoiseDecay,200,600},{SNoiseColor,3000,9000},{SNoiseBand,10,50},{SSnap,20,70}};
  case 6: return {{STune,170,260},{SBody,45,85},{SNoise,55,85},{SNoiseDecay,110,250},{SNoiseColor,1500,3800},{SDrive,40,85},{STone,2500,7000}};
  case 7: return {{STune,200,300},{SDrop,10,26},{SBody,60,95},{SBodyDecay,70,160},{SOvertone,30,80},{SRatio,1.6f,2.8f},{SNoise,60,95},{SNoiseDecay,110,260},{SSnap,40,90}};
  default: return {};
 }
 switch (style) {
  case 1: return {{HTune,180,420},{HMetal,50,90},{HHighpass,6000,10000},{HClosedDecay,15,38},{HOpenDecay,200,420},{HShape,45,90}};
  case 2: return {{HMetal,30,70},{HFreq,9000,14000},{HHighpass,4000,8000},{HClosedDecay,60,120},{HOpenDecay,700,1500},{HRing,30,80},{HShape,0,35}};
  case 3: return {{HTune,120,220},{HMetal,25,60},{HFreq,4500,8000},{HHighpass,2500,5000},{HClosedDecay,35,80},{HOpenDecay,350,800},{HTone,5000,12000}};
  case 4: return {{HMetal,60,100},{HFreq,11000,16000},{HQ,10,45},{HHighpass,7000,12000},{HClosedDecay,20,55},{HOpenDecay,250,600}};
  case 5: return {{HTune,300,800},{HMetal,90,100},{HFreq,8000,15000},{HQ,35,80},{HHighpass,5000,10000},{HRing,40,90},{HDrive,10,50}};
  case 6: return {{HTune,120,260},{HMetal,20,60},{HFreq,3500,7000},{HQ,25,70},{HHighpass,2000,5000},{HDrive,30,80},{HTone,4000,9000}};
  case 7: return {{HMetal,40,85},{HHighpass,3500,8000},{HClosedDecay,60,120},{HOpenDecay,1000,2400},{HShape,0,25},{HRing,50,100}};
  default: return {};
 }
}

inline bool isLogRange(const ParamSpec& s) { return s.kind == Kind::Float && s.min > 0.f && s.max / s.min > 6.f; }

// One value inside [lo, hi]: on a log scale where the parameter spans decades (Hz, ms), else linear. Choices and integers are whole.
inline float draw(const ParamSpec& s, float lo, float hi, float u) {
 float x;
 if (isLogRange(s) && lo > 0.f) x = std::exp(std::log(lo) + (std::log(hi) - std::log(lo)) * u);
 else x = lo + (hi - lo) * u;
 if (s.kind != Kind::Float) x = std::round(x);
 return std::clamp(x, s.min, s.max);
}

// A new sound for one voice in a style (0 = any). Only that voice's shaping parameters change.
inline void generate(Values& v, int voice, int style, std::uint32_t seed) {
 Random r(seed * 31u + static_cast<std::uint32_t>(voice) * 7919u + static_cast<std::uint32_t>(style) * 104729u);
 auto ranges = baseRanges(voice);
 for (const auto& o : styleRanges(voice, style))
  for (auto& b : ranges) if (b.param == o.param) { b.lo = o.lo; b.hi = o.hi; }
 for (const auto& b : ranges) {
  const auto& spec = specs()[static_cast<std::size_t>(b.param)];
  v[static_cast<std::size_t>(b.param)] = draw(spec, b.lo, b.hi, r.next());
 }
 // a tone filter drawn at its top means "off"
 for (int p : {P::KTone, P::STone, P::HTone})
  if (v[static_cast<std::size_t>(p)] > specs()[static_cast<std::size_t>(p)].max * .85f) v[static_cast<std::size_t>(p)] = specs()[static_cast<std::size_t>(p)].max;
}

// Moves each parameter of the voice by up to `amount` (0..1) of its range (on its own scale), staying inside the range.
inline void mutate(Values& v, int voice, float amount, std::uint32_t seed) {
 Random r(seed * 17u + static_cast<std::uint32_t>(voice) * 6007u + 91u);
 for (int p : voiceParams(voice)) {
  const auto& s = specs()[static_cast<std::size_t>(p)];
  float& x = v[static_cast<std::size_t>(p)];
  const float step = (r.next() * 2.f - 1.f) * amount;
  if (s.kind == Kind::Choice || s.kind == Kind::Bool || s.kind == Kind::Int) {
   if (r.next() < amount * .5f) x = std::round(s.min + r.next() * (s.max - s.min));
   continue;
  }
  if (isLogRange(s)) {
   const float t = (std::log(x) - std::log(s.min)) / (std::log(s.max) - std::log(s.min));
   x = std::exp(std::log(s.min) + std::clamp(t + step, 0.f, 1.f) * (std::log(s.max) - std::log(s.min)));
  } else {
   x = s.min + std::clamp((x - s.min) / (s.max - s.min) + step, 0.f, 1.f) * (s.max - s.min);
  }
  x = std::clamp(x, s.min, s.max);
 }
}

} // namespace inverso_abismo::forge::gen
