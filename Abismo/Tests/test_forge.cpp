// FORGE: every voice sounds and dies away, the kick sits on its pitch and sweeps down, the open hat is cut by the
// closed one, velocity and variation behave, the generator draws valid, audible sounds, in every style, from any seed;
// every kit; sample rates from 44.1 to 192 kHz; a parameter storm.
#include "TestUtil.h"
#include "../Source/DSP/ForgeEngine.h"
#include "../Source/DSP/ForgeGenerator.h"
#include "../Source/DSP/ForgeLevel.h"
#include <cstdio>
#include <random>

namespace F = inverso_abismo::forge;
using test::verify;
using namespace F::P;

static test::Stereo play(F::Engine& e, int n) {
 test::Stereo s{std::vector<float>(static_cast<std::size_t>(n)), std::vector<float>(static_cast<std::size_t>(n))};
 for (int i = 0; i < n; i += 256) e.render(s.l.data() + i, s.r.data() + i, std::min(256, n - i));
 return s;
}

// One voice alone, at full velocity: `voice` 0 kick, 1 snare, 2 closed hat, 3 open hat.
static test::Stereo hit(const F::Values& v, int voice, int sr, float seconds = 10.f, float vel = 1.f) {
 F::Engine e; e.setValues(v); e.prepare(sr);
 e.trigger(voice, vel);
 auto s = play(e, static_cast<int>(seconds * static_cast<float>(sr)));
 verify(e.activeVoices() == 0, "a hit must free its voice by itself");
 return s;
}

static void sane(const test::Stereo& s, const char* what, float minimum = .02f) {
 char text[200];
 std::snprintf(text, sizeof text, "%s: not finite", what);
 verify(test::finite(s), text);
 std::snprintf(text, sizeof text, "%s: past full scale (%.3f)", what, static_cast<double>(test::peak(s)));
 verify(test::peak(s) <= 1.0001f, text);
 std::snprintf(text, sizeof text, "%s: silent (peak %.4f)", what, static_cast<double>(test::peak(s)));
 verify(test::peak(s) >= minimum, text);
}

int main() {
 const int sr = 48000;
 // 1. every default voice sounds, stays under full scale and ends
 for (int voice = 0; voice < 4; ++voice) {
  const auto s = hit(F::defaults(), voice, sr);
  sane(s, "default voice");
  const auto tail = test::rms(s.l, s.l.size() - sr, s.l.size());
  verify(tail < 1e-5f, "a voice must decay to silence");
  std::printf("voice %d: peak %.2f\n", voice, static_cast<double>(test::peak(s)));
 }

 // 2. the kick is on its pitch, and falls from the sweep to it
 {
  auto v = F::defaults();
  v[KBody] = 0; v[KSweep] = 0; v[KClick] = 0; v[KDrive] = 0; v[KTone] = 22000; v[KDecay] = 1500; v[KTune] = 60; v[Variation] = 0; v[KPunch] = 0; v[Output] = 0; v[KPan] = 0;
  const auto s = hit(v, 0, sr, 4.f);
  const double f = test::frequency(s.l, sr, sr / 20, sr / 2);
  std::printf("kick pitch %.2f Hz (60 expected)\n", f);
  verify(std::abs(f - 60.0) < 1.5, "the kick is not on its pitch");
  v[KSweep] = 36; v[KSweepTime] = 80;
  const auto sw = hit(v, 0, sr, 4.f);
  const double early = test::frequency(sw.l, sr, sr / 400, sr / 18), late = test::frequency(sw.l, sr, sr / 2, sr);
  std::printf("kick sweep: %.0f Hz early, %.1f Hz late\n", early, late);
  verify(early > 2.5 * late && std::abs(late - 60.0) < 3.0, "the kick must fall from its sweep to its pitch");
 }

 // 2b. the notes: the General MIDI ones by default, and any you set (the neighbours keep playing)
 {
  auto v = F::defaults();
  auto plays = [&](const F::Values& vv, int note) { F::Engine e; e.setValues(vv); e.prepare(sr); e.noteOn(note, 1.f); return e.activeVoices() > 0; };
  verify(plays(v, 36) && plays(v, 38) && plays(v, 42) && plays(v, 46) && plays(v, 35) && plays(v, 40) && plays(v, 44), "the General MIDI notes must play");
  verify(!plays(v, 60) && !plays(v, 39) && !plays(v, 0), "a note that is not mapped must be silent");
  v[KickNote] = 60; v[SnareNote] = 62; v[ClosedNote] = 64; v[OpenNote] = 65;
  verify(plays(v, 60) && plays(v, 62) && plays(v, 64) && plays(v, 65), "the notes that were set must play");
  F::Engine e; e.setValues(v); e.prepare(sr); e.noteOn(62, 1.f);
  const auto s = play(e, sr / 4);
  F::Engine k; k.setValues(v); k.prepare(sr); k.noteOn(60, 1.f);
  const auto kk = play(k, sr / 4);
  verify(test::rms(s.l) > 1e-3f && test::rms(kk.l) > 1e-3f, "the set notes must sound");
  std::puts("MIDI notes: pass");
 }

 // 2c. an engine for one piece plays only its own voices
 {
  F::Engine e; e.setValues(F::defaults()); e.prepare(sr); e.setVoices(F::voiceMask(F::Piece::Snare));
  e.noteOn(36, 1.f); e.noteOn(42, 1.f); e.noteOn(46, 1.f); e.trigger(0, 1.f); e.trigger(3, 1.f);
  verify(e.activeVoices() == 0, "a snare engine must not play the other voices");
  e.noteOn(38, 1.f);
  verify(e.activeVoices() == 1, "a snare engine must play the snare");
  verify(F::layout(F::Piece::Kick).specs.size() < F::specs().size() && F::layout(F::Piece::Hats).local[static_cast<std::size_t>(F::P::HTune)] >= 0 && F::layout(F::Piece::Hats).local[static_cast<std::size_t>(F::P::KTune)] < 0, "each piece has its own parameters");
  std::puts("one engine per piece: pass");
 }

 // 3. the closed hat cuts the open one (and only when asked)
 {
  auto v = F::defaults();
  v[Variation] = 0;
  auto level = [&](float choke) {
   v[HChoke] = choke;
   F::Engine e; e.setValues(v); e.prepare(sr);
   e.noteOn(F::openNote, 1.f);
   play(e, sr / 10);
   e.noteOn(F::closedNote, 1.f);
   play(e, sr / 50);                       // the closed hat is also short: wait until only the open one could be left
   const auto s = play(e, sr / 5);
   return test::rms(s.l, static_cast<std::size_t>(sr / 10));
  };
  const float cut = level(1.f), free = level(0.f);
  std::printf("open hat after a closed one: %.5f cut, %.5f free\n", static_cast<double>(cut), static_cast<double>(free));
  verify(cut < free * .5f, "the closed hat must cut the open one");
 }

 // 4. velocity and variation
 {
  auto v = F::defaults();
  v[Variation] = 0; v[KClick] = 0;
  const float soft = test::peak(hit(v, 0, sr, 1.f, .25f)), loud = test::peak(hit(v, 0, sr, 1.f, 1.f));
  verify(loud > soft * 1.5f, "velocity must change the level");
  const auto a = hit(v, 0, sr, 1.f), b = hit(v, 0, sr, 1.f);
  bool same = true; for (std::size_t i = 0; i < a.l.size(); ++i) same = same && a.l[i] == b.l[i];
  verify(same, "without variation and click, two kicks must be identical");
  v[Variation] = 100;
  F::Engine e; e.setValues(v); e.prepare(sr);
  e.trigger(0, 1.f); const auto x = play(e, sr / 2); e.allSoundOff();
  e.trigger(0, 1.f); const auto y = play(e, sr / 2);
  double diff = 0; for (std::size_t i = 0; i < x.l.size(); ++i) diff += std::abs(x.l[i] - y.l[i]);
  verify(diff > 1.0, "variation must make hits differ");
 }

 // 5. a retriggered voice is faded, never cut: a roll of kicks has no jump beyond what one kick makes by itself
 {
  auto v = F::defaults();
  v[Variation] = 0;
  auto steps = [](const test::Stereo& s) { float w = 0; for (std::size_t i = 1; i < s.l.size(); ++i) w = std::max(w, std::abs(s.l[i] - s.l[i - 1])); return w; };
  const float single = steps(hit(v, 0, sr, 2.f));
  F::Engine e; e.setValues(v); e.prepare(sr);
  test::Stereo all;
  for (int k = 0; k < 40; ++k) { e.noteOn(F::kickNote, 1.f); auto s = play(e, 700 + 13 * k); all.l.insert(all.l.end(), s.l.begin(), s.l.end()); all.r.insert(all.r.end(), s.r.begin(), s.r.end()); }
  sane(all, "a roll of kicks");
  std::printf("largest step: %.3f in one kick, %.3f in a roll of 40\n", static_cast<double>(single), static_cast<double>(steps(all)));
  verify(steps(all) < 2.0f * single + .05f, "retriggering must not click");
  F::Engine m; m.setValues(F::defaults()); m.prepare(sr);
  test::Stereo mix;
  for (int k = 0; k < 8; ++k) { m.noteOn(F::kickNote, 1.f); m.noteOn(F::snareNote, 1.f); m.noteOn(F::openNote, 1.f); auto s = play(m, 300 + 41 * k); mix.l.insert(mix.l.end(), s.l.begin(), s.l.end()); mix.r.insert(mix.r.end(), s.r.begin(), s.r.end()); }
  sane(mix, "all voices at once");
 }

 // 6. every kit, every voice
 for (std::size_t p = 0; p < F::presets().size(); ++p)
  for (int voice = 0; voice < 4; ++voice) {
   char name[120];
   std::snprintf(name, sizeof name, "kit %s voice %d", F::presets()[p].name, voice);
   sane(hit(F::presetValues(p), voice, sr), name, .05f);
  }
 std::puts("every kit plays every voice: pass");

 // 6b. every kit is levelled: each voice at the target loudness (or held back by its peak / its LEVEL range)
 {
  int checked = 0;
  for (std::size_t p = 0; p < F::presets().size(); ++p)
   for (int voice = 0; voice < 4; ++voice) {
    const auto v = F::presetValues(p);
    const auto m = F::measure(v, voice);
    const float level = v[static_cast<std::size_t>(F::levelParam(voice))];
    const bool held = m.peak > .86 || level <= F::specs()[static_cast<std::size_t>(F::levelParam(voice))].min + .1f || level >= F::specs()[static_cast<std::size_t>(F::levelParam(voice))].max - .1f;
    if (!held) { verify(std::abs(m.lufs - F::targetLufs) < 1.0, "a factory kit voice is off its loudness target"); ++checked; }
   }
  std::printf("%d kit voices on the loudness target (the rest held by their peak)\n", checked);
  verify(checked >= 40, "too few kit voices on target");
  // the generator levels what it draws
  int onTarget = 0, drawn = 0;
  for (int voice = 0; voice < 3; ++voice)
   for (std::uint32_t seed = 1; seed <= 10; ++seed) {
    auto v = F::defaults();
    F::gen::generate(v, voice, 0, seed);
    F::levelVoice(v, voice);
    if (voice == 2) F::levelVoice(v, 3);
    const auto m = F::measure(v, voice);
    ++drawn;
    if (std::abs(m.lufs - F::targetLufs) < 1.0 || m.peak > .86) ++onTarget;
   }
  std::printf("%d of %d generated voices levelled\n", onTarget, drawn);
  verify(onTarget >= drawn - 2, "the generated voices are not levelled");
 }

 // 7. the generator: valid, audible, repeatable, in every style, for many seeds
 {
  verify(std::string(F::specs()[GenKickStyle].choices) == F::gen::styleNames(0) && std::string(F::specs()[GenSnareStyle].choices) == F::gen::styleNames(1) &&
         std::string(F::specs()[GenHatStyle].choices) == F::gen::styleNames(2), "the style menus must be the generator's styles");
  int made = 0;
  for (int voice = 0; voice < 3; ++voice)
   for (int style = 0; style < F::gen::numStyles; ++style)
    for (std::uint32_t seed = 1; seed <= 12; ++seed) {
     auto v = F::defaults();
     F::gen::generate(v, voice, style, seed);
     for (std::size_t i = 0; i < v.size(); ++i) {
      const auto& s = F::specs()[i];
      verify(v[i] >= s.min - 1e-4f && v[i] <= s.max + 1e-4f, "the generator left a parameter out of its range");
     }
     char name[120];
     std::snprintf(name, sizeof name, "generated voice %d style %d seed %u", voice, style, static_cast<unsigned>(seed));
     if (voice == 0) sane(hit(v, 0, sr), name);
     else if (voice == 1) sane(hit(v, 1, sr), name);
     else { sane(hit(v, 2, sr), name); sane(hit(v, 3, sr), name); }
     ++made;
    }
  std::printf("%d generated sounds: valid and audible\n", made);
  auto a = F::defaults(), b = F::defaults(), c = F::defaults();
  F::gen::generate(a, 0, 2, 5); F::gen::generate(b, 0, 2, 5); F::gen::generate(c, 0, 2, 6);
  verify(a == b, "the same seed must give the same sound");
  verify(!(a == c), "another seed must give another sound");
  // only the asked voice changes, and never level, pan or the global settings
  auto base = F::presetValues(3), g = base;
  F::gen::generate(g, 1, 0, 9);
  for (int p : {KTune, KSweep, KDecay, KClick, HTune, HMetal, HOpenDecay, KLevel, KPan, SLevel, SPan, HClosedLevel, HOpenLevel, HPan, Output, VelSens, Variation, HChoke})
   verify(g[static_cast<std::size_t>(p)] == base[static_cast<std::size_t>(p)], "generating the snare must leave the other voices and the levels alone");
  verify(!(g == base), "generating the snare must change the snare");
  // a style means what it says
  double tune808 = 0, tuneTight = 0;
  for (std::uint32_t seed = 1; seed <= 30; ++seed) {
   auto d = F::defaults(), t = F::defaults();
   F::gen::generate(d, 0, 1, seed); F::gen::generate(t, 0, 3, seed);
   tune808 += d[KTune]; tuneTight += t[KTune];
   verify(d[KDecay] > 800.f && t[KDecay] < 270.f, "808 Deep must be long and Tight short");
  }
  verify(tune808 < tuneTight, "808 Deep must sit lower than Tight");
  // mutate: small steps stay near, and stay valid
  auto m = F::presetValues(1);
  auto n = m;
  F::gen::mutate(n, 0, .05f, 3);
  for (int p : {KTune, KSweepTime, KDecay, KClickTone}) {
   const auto& s = F::specs()[static_cast<std::size_t>(p)];
   const double a1 = std::log(m[static_cast<std::size_t>(p)]), b1 = std::log(n[static_cast<std::size_t>(p)]);
   verify(std::abs(a1 - b1) <= .06 * (std::log(s.max) - std::log(s.min)) + 1e-4, "a small mutation must be small");
  }
  for (std::size_t i = 0; i < n.size(); ++i) verify(n[i] >= F::specs()[i].min && n[i] <= F::specs()[i].max, "mutation left the range");
 }

 // 8. other sample rates
 for (int rate : {44100, 96000, 192000}) {
  for (int voice = 0; voice < 4; ++voice) sane(hit(F::presetValues(static_cast<std::size_t>(voice)), voice, rate, 10.f), "sample rate", .05f);
 }
 std::puts("44.1, 96 and 192 kHz: pass");

 // 9. a storm: random values and hits, never out of range, never not-a-number
 {
  std::mt19937 g(11);
  std::uniform_real_distribution<float> u(0, 1);
  F::Engine e; e.prepare(sr);
  std::vector<float> l(256), r(256);
  for (int block = 0; block < 4000; ++block) {
   if (block % 7 == 0) {
    F::Values v;
    for (std::size_t i = 0; i < v.size(); ++i) { const auto& s = F::specs()[i]; v[i] = s.min + u(g) * (s.max - s.min); if (s.kind != F::Kind::Float) v[i] = std::round(v[i]); }
    e.setValues(v);
   }
   if (block % 3 == 0) e.trigger(static_cast<int>(g() % 4), u(g));
   e.render(l.data(), r.data(), 256);
   for (int i = 0; i < 256; ++i) verify(std::isfinite(l[static_cast<std::size_t>(i)]) && std::abs(l[static_cast<std::size_t>(i)]) <= 1.0001f && std::isfinite(r[static_cast<std::size_t>(i)]) && std::abs(r[static_cast<std::size_t>(i)]) <= 1.0001f, "storm output invalid");
  }
  std::puts("parameter storm: pass");
 }
 std::puts("Forge tests passed");
}
