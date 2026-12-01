// Sets the four LEVELs of every FORGE kit so each voice plays at the same loudness (ForgeLevel.h), and prints them as
// "index voice level"; Tools/calibrate_forge_presets.py patches them into ForgeParams.h.
// Build: g++ -std=c++20 -O2 -I<Abismo> calibrate_forge_presets.cpp
#include "../Source/DSP/ForgeLevel.h"
#include <cstdio>
namespace F = inverso_abismo::forge;
int main() {
 for (std::size_t p = 0; p < F::presets().size(); ++p) {
  auto v = F::presetValues(p);
  for (int voice = 0; voice < 4; ++voice) {
   F::levelVoice(v, voice);
   std::printf("%zu|%d|%.1f\n", p, voice, static_cast<double>(v[static_cast<std::size_t>(F::levelParam(voice))]));
  }
 }
}
