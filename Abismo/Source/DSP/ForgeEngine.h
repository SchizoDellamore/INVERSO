#pragma once
// FORGE: three synthesised drums, each built from a few simple parts you can shape.
//   kick   a sine (or triangle, or squarer) whose pitch falls from high to low, a click, drive and a low-pass
//   snare  two tuned oscillators with a pitch drop, filtered noise with its own decay, a snap, drive and a low-pass
//   hat    six detuned square oscillators (the metal of the 808) mixed with noise, high-passed and band-passed;
//          a closed and an open hat that share the sound and differ in length, the closed one cutting the open one
// A hit takes its settings when it starts (the next hit hears a knob you turn), a retriggered voice fades out in
// 2 ms instead of clicking, and the sum ends in a soft clip so that no setting can leave a hit past full scale.
// Portable (no JUCE).
#include "ForgeParams.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace inverso_abismo::forge {

namespace detail {
constexpr double twoPi = 6.283185307179586476925286766559;

struct Rng {
 std::uint32_t s = 0x1234567u;
 float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return static_cast<float>(static_cast<std::int32_t>(s)) * (1.f / 2147483648.f); }   // -1..1
 float uni() { return .5f * (next() + 1.f); }   // 0..1
};

inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
inline double t60Coef(double ms, double sr) { return std::exp(-6.907755 / (sr * std::max(.0001, ms * .001))); }   // 60 dB in `ms`

// TPT state variable filter: low-pass, band-pass and high-pass at once.
struct Svf {
 double ic1 = 0, ic2 = 0, a1 = 0, a2 = 0, a3 = 0, k = 1;
 void set(double fc, double q, double sr) {
  fc = std::clamp(fc, 10.0, .45 * sr);
  const double g = std::tan(3.14159265358979323846 * fc / sr);
  k = 1.0 / std::max(.1, q);
  a1 = 1.0 / (1.0 + g * (g + k)); a2 = g * a1; a3 = g * a2;
 }
 void run(double v, double& lp, double& bp, double& hp) {
  const double v3 = v - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
  ic1 = 2 * v1 - ic1; ic2 = 2 * v2 - ic2;
  bp = v1; lp = v2; hp = v - k * v1 - v2;
 }
 double lowpass(double v) { double l, b, h; run(v, l, b, h); return l; }
 double bandpass(double v) { double l, b, h; run(v, l, b, h); return b; }
 double highpass(double v) { double l, b, h; run(v, l, b, h); return h; }
};

// Drive: soft (tanh), hard (clip) or fold (a wavefolder). Zero is a straight wire; the shapers keep full scale at full scale.
inline double drive(int type, double x, double amount) {
 if (amount <= 1e-4) return x;
 if (type == 1) return std::clamp(x * (1.0 + amount * 14.0), -1.0, 1.0);
 if (type == 2) return std::sin(x * (1.0 + amount * 3.0) * 1.5707963267948966);
 const double g = 1.0 + amount * 14.0;
 return std::tanh(g * x) / std::tanh(g);
}

// A fast fade for a voice that is retriggered or choked.
struct Fade {
 float level = 1.f, step = 0.f;
 void start(double sr, double ms) { step = static_cast<float>(1.0 / (sr * ms * .001)); }
 bool running() const { return step > 0.f; }
 float next() { if (step > 0.f) { level -= step; if (level < 0.f) level = 0.f; } return level; }
};

inline double polyBlep(double t, double dt) {
 if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
 if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
 return 0.0;
}
} // namespace detail

class Kick {
public:
 bool active() const { return alive; }
 void fadeOut(double rate) { if (alive) fade.start(rate, 2.0); }
 void start(const Values& v, float vel, double sampleRate, detail::Rng& rng) {
  using namespace P;
  sr = sampleRate;
  const double var = v[Variation] * .01;
  const double j = 1.0 + .03 * var * rng.next();
  f0 = v[KTune] * j;
  delta = f0 * (std::exp2(v[KSweep] / 12.0) - 1.0);
  sweepCoef = std::exp(-1.0 / (sr * std::max(.001, v[KSweepTime] * .001)));
  ampCoef = detail::t60Coef(v[KDecay] * (1.0 + .15 * var * rng.next()), sr);
  punch = v[KPunch] * .01;
  boost = punch * 2.0;
  boostCoef = std::exp(-1.0 / (sr * .006));
  phase = .25 * punch;
  body = v[KBody] * .01;
  const double velAccent = .3 + .7 * vel;
  clickLevel = v[KClick] * .01 * velAccent * 1.4;
  clickEnv = 1.0;
  clickCoef = std::exp(-1.0 / (sr * .0016));
  clickFilter = {}; clickFilter.set(v[KClickTone], 1.3, sr);
  driveType = static_cast<int>(std::lround(v[KDriveType]));
  driveAmount = v[KDrive] * .01;
  tone = {}; tone.set(v[KTone] >= 21900.f ? .45 * sr : v[KTone], .707, sr);
  toneOff = v[KTone] >= 21900.f;
  amp = 1.0; n = 0;
  fadeIn = std::max(1.0, sr * .0004);
  gain = (1.0 - v[VelSens] * .01) + v[VelSens] * .01 * std::pow(static_cast<double>(vel), 1.3);
  fade = {};
  alive = true;
  noise = &rng;
 }
 double render() {
  if (!alive) return 0.0;
  const double f = f0 + delta;
  delta *= sweepCoef;
  phase += f / sr; if (phase >= 1.0) phase -= 1.0;
  const double s = std::sin(detail::twoPi * phase);
  const double tri = .6366197723675814 * std::asin(s), sq = std::tanh(4.0 * s) * 1.0003;
  const double shaped = body < .5 ? s + (tri - s) * body * 2.0 : tri + (sq - tri) * (body - .5) * 2.0;
  const double env = amp * std::min(1.0, static_cast<double>(n) / fadeIn);
  amp *= ampCoef;
  const double punchGain = (1.0 + boost) / (1.0 + punch);
  boost *= boostCoef;
  double click = 0.0;
  if (clickLevel > 0.0) { click = clickFilter.bandpass(noise->next()) * clickEnv * clickLevel; clickEnv *= clickCoef; }
  double x = shaped * env * punchGain * .85 + click;
  x = detail::drive(driveType, x, driveAmount);
  if (!toneOff) x = tone.lowpass(x);
  ++n;
  if (amp < 1e-5 && n > 64) alive = false;
  const double out = x * gain * fade.next();
  if (fade.running() && fade.level <= 0.f) alive = false;
  return out;
 }
private:
 detail::Rng* noise = nullptr;
 detail::Svf clickFilter, tone;
 detail::Fade fade;
 double sr = 48000, f0 = 50, delta = 0, sweepCoef = .99, ampCoef = .999, punch = 0, boost = 0, boostCoef = .99, phase = 0, body = 0;
 double clickLevel = 0, clickEnv = 0, clickCoef = .99, driveAmount = 0, amp = 0, fadeIn = 1, gain = 1;
 long long n = 0;
 int driveType = 0;
 bool alive = false, toneOff = true;
};

class Snare {
public:
 bool active() const { return alive; }
 void fadeOut(double rate) { if (alive) fade.start(rate, 2.0); }
 void start(const Values& v, float vel, double sampleRate, detail::Rng& rng) {
  using namespace P;
  sr = sampleRate;
  const double var = v[Variation] * .01;
  f0 = v[STune] * (1.0 + .03 * var * rng.next());
  dropRatio = std::exp2(v[SDrop] / 12.0) - 1.0;
  dropEnv = 1.0;
  dropCoef = std::exp(-1.0 / (sr * std::max(.001, v[SDropTime] * .001)));
  bodyLevel = v[SBody] * .01;
  bodyCoef = detail::t60Coef(v[SBodyDecay] * (1.0 + .15 * var * rng.next()), sr);
  overtone = v[SOvertone] * .01;
  ratio = v[SRatio];
  noiseLevel = v[SNoise] * .01;
  noiseCoef = detail::t60Coef(v[SNoiseDecay] * (1.0 + .15 * var * rng.next()), sr);
  narrow = v[SNoiseBand] * .01;
  hp = {}; hp.set(v[SNoiseColor], .707, sr);
  bp = {}; bp.set(std::min(v[SNoiseColor] * 1.3, .45 * sr), .6 + narrow * 4.0, sr);
  const double velAccent = .3 + .7 * vel;
  snapLevel = v[SSnap] * .01 * velAccent * 1.3;
  snapEnv = 1.0;
  snapCoef = std::exp(-1.0 / (sr * .0025));
  snapFilter = {}; snapFilter.set(2500.0, .8, sr);
  driveType = static_cast<int>(std::lround(v[SDriveType]));
  driveAmount = v[SDrive] * .01;
  tone = {}; tone.set(v[STone] >= 21900.f ? .45 * sr : v[STone], .707, sr);
  toneOff = v[STone] >= 21900.f;
  phase1 = phase2 = 0.0;
  bodyAmp = noiseAmp = 1.0; n = 0;
  fadeIn = std::max(1.0, sr * .0003);
  gain = (1.0 - v[VelSens] * .01) + v[VelSens] * .01 * std::pow(static_cast<double>(vel), 1.3);
  fade = {};
  alive = true;
  noise = &rng;
 }
 double render() {
  if (!alive) return 0.0;
  const double f = f0 * (1.0 + dropRatio * dropEnv);
  dropEnv *= dropCoef;
  phase1 += f / sr; if (phase1 >= 1.0) phase1 -= 1.0;
  phase2 += f * ratio / sr; if (phase2 >= 1.0) phase2 -= 1.0;
  const double tones = (std::sin(detail::twoPi * phase1) + overtone * .7 * std::sin(detail::twoPi * phase2)) / (1.0 + .7 * overtone);
  const double bodyOut = tones * bodyAmp;
  bodyAmp *= bodyCoef;
  double nz = hp.highpass(noise->next());
  if (narrow > 0.0) nz = nz * (1.0 - narrow) + bp.bandpass(nz) * narrow * 2.2;
  const double noiseOut = nz * noiseAmp * std::min(1.0, static_cast<double>(n) / fadeIn);
  noiseAmp *= noiseCoef;
  double snap = 0.0;
  if (snapLevel > 0.0) { snap = snapFilter.highpass(noise->next()) * snapEnv * snapLevel; snapEnv *= snapCoef; }
  double x = bodyOut * bodyLevel * .85 + noiseOut * noiseLevel * .75 + snap;
  x = detail::drive(driveType, x, driveAmount);
  if (!toneOff) x = tone.lowpass(x);
  ++n;
  if (bodyAmp < 1e-5 && noiseAmp < 1e-5 && n > 64) alive = false;
  const double out = x * gain * fade.next();
  if (fade.running() && fade.level <= 0.f) alive = false;
  return out;
 }
private:
 detail::Rng* noise = nullptr;
 detail::Svf hp, bp, snapFilter, tone;
 detail::Fade fade;
 double sr = 48000, f0 = 190, dropRatio = 0, dropEnv = 0, dropCoef = .99, bodyLevel = 0, bodyCoef = .999, overtone = 0, ratio = 1.6;
 double noiseLevel = 0, noiseCoef = .999, narrow = 0, snapLevel = 0, snapEnv = 0, snapCoef = .99, driveAmount = 0;
 double phase1 = 0, phase2 = 0, bodyAmp = 0, noiseAmp = 0, fadeIn = 1, gain = 1;
 long long n = 0;
 int driveType = 0;
 bool alive = false, toneOff = true;
};

class Hat {
public:
 bool active() const { return alive; }
 void fadeOut(double rate, double ms = 2.0) { if (alive) fade.start(rate, ms); }
 void start(const Values& v, bool open, float vel, double sampleRate, detail::Rng& rng) {
  using namespace P;
  static const double ratios[6] = {1.0, 1.4835, 1.8004, 2.5462, 2.6305, 3.8967};   // the 808's six oscillators, as ratios of the lowest
  sr = sampleRate;
  const double var = v[Variation] * .01;
  const double base = v[HTune] * (1.0 + .02 * var * rng.next());
  for (int i = 0; i < 6; ++i) {
   freq[i] = std::min(base * ratios[i], .4 * sr);
   phase[i] = var > 0.0 ? static_cast<double>(rng.uni()) : 0.0;
  }
  metal = v[HMetal] * .01;
  const double decay = (open ? v[HOpenDecay] : v[HClosedDecay]) * (1.0 + .12 * var * rng.next());
  decaySeconds = std::max(.002, decay * .001);
  power = 1.0 + v[HShape] * .01 * 2.0;
  ring = v[HRing] * .01;
  hp = {}; hp.set(v[HHighpass], .707, sr);
  band = {}; band.set(v[HFreq], .4 + v[HQ] * .01 * 6.0, sr);
  bandGain = 1.0 + (.4 + v[HQ] * .01 * 6.0) * .5;
  driveAmount = v[HDrive] * .01;
  tone = {}; tone.set(v[HTone] >= 21900.f ? .45 * sr : v[HTone], .707, sr);
  toneOff = v[HTone] >= 21900.f;
  gain = (1.0 - v[VelSens] * .01) + v[VelSens] * .01 * std::pow(static_cast<double>(vel), 1.3);
  n = 0;
  fadeIn = std::max(1.0, sr * .00015);
  fade = {};
  alive = true;
  noise = &rng;
 }
 double render() {
  if (!alive) return 0.0;
  double sum = 0.0;
  for (int i = 0; i < 6; ++i) {
   const double dt = freq[i] / sr;
   phase[i] += dt; if (phase[i] >= 1.0) phase[i] -= 1.0;
   sum += (phase[i] < .5 ? 1.0 : -1.0) + detail::polyBlep(phase[i], dt) - detail::polyBlep(std::fmod(phase[i] + .5, 1.0), dt);
  }
  const double metalOut = sum * (1.0 / 4.0);
  const double nz = noise->next() * .8;
  double x = metal * metalOut + (1.0 - metal) * nz;
  x = band.bandpass(hp.highpass(x)) * bandGain;
  const double t = static_cast<double>(n) / (sr * decaySeconds);
  const double u = 6.907755 * t;
  const double main = std::exp(-std::pow(u, power));
  const double tail = std::exp(-u / 3.0);
  const double env = ((1.0 - .5 * ring) * main + .5 * ring * tail) * std::min(1.0, static_cast<double>(n) / fadeIn);
  x *= env;
  x = detail::drive(0, x, driveAmount);
  if (!toneOff) x = tone.lowpass(x);
  ++n;
  if (u > 24.0) alive = false;
  const double out = x * gain * fade.next();
  if (fade.running() && fade.level <= 0.f) alive = false;
  return out;
 }
private:
 detail::Rng* noise = nullptr;
 detail::Svf hp, band, tone;
 detail::Fade fade;
 double sr = 48000, freq[6] = {}, phase[6] = {}, metal = 0, decaySeconds = .05, power = 1, ring = 0, bandGain = 1, driveAmount = 0, gain = 1, fadeIn = 1;
 long long n = 0;
 bool alive = false, toneOff = true;
};

class Engine {
public:
 void prepare(double sampleRate) {
  sr = sampleRate;
  smooth = 1.0 - std::exp(-1.0 / (sr * .02));
  outSmooth = outGain;
  allSoundOff();
 }
 // Which voices this engine plays (bit mask: 1 kick, 2 snare, 4 closed hat, 8 open hat): a plugin for one piece plays only its own.
 void setVoices(int mask) { voices = mask; }
 void setValues(const Values& v) {
  values = v;
  outGain = detail::dbToGain(v[P::Output]);
 }
 const Values& current() const { return values; }
 void noteOn(int note, float velocity) {
  if (velocity <= 0.f) return;
  // the notes you set first, then the General MIDI neighbours (35 kick; 37, 40 snare; 44 closed hat)
  using namespace P;
  const int mine[4] = {static_cast<int>(std::lround(values[KickNote])), static_cast<int>(std::lround(values[SnareNote])),
                       static_cast<int>(std::lround(values[ClosedNote])), static_cast<int>(std::lround(values[OpenNote]))};
  for (int voice = 0; voice < 4; ++voice) if (note == mine[voice]) { trigger(voice, velocity); return; }
  switch (note) {
   case 35: trigger(0, velocity); break;
   case 37: case 40: trigger(1, velocity); break;
   case 44: trigger(2, velocity); break;
   default: break;
  }
 }
 void noteOff(int) {}
 // 0 kick, 1 snare, 2 closed hat, 3 open hat (also called by the plugin's own audition buttons)
 void trigger(int voice, float velocity) {
  using namespace P;
  if (!(voices & (1 << voice))) return;
  velocity = std::clamp(velocity, .01f, 1.f);
  switch (voice) {
   case 0: { auto& next = kicks[kickAt ^ 1]; kicks[kickAt].fadeOut(sr); kickAt ^= 1; next.start(values, velocity, sr, rng); break; }
   case 1: { auto& next = snares[snareAt ^ 1]; snares[snareAt].fadeOut(sr); snareAt ^= 1; next.start(values, velocity, sr, rng); break; }
   case 2:
    if (values[HChoke] >= .5f) for (auto& o : opens) o.fadeOut(sr, 4.0);
    { auto& next = closed[closedAt ^ 1]; closed[closedAt].fadeOut(sr); closedAt ^= 1; next.start(values, false, velocity, sr, rng); }
    break;
   case 3: { auto& next = opens[openAt ^ 1]; opens[openAt].fadeOut(sr); openAt ^= 1; next.start(values, true, velocity, sr, rng); break; }
   default: break;
  }
 }
 void allSoundOff() {
  for (auto& k : kicks) k = {};
  for (auto& s : snares) s = {};
  for (auto& h : closed) h = {};
  for (auto& h : opens) h = {};
 }
 int activeVoices() const {
  int n = 0;
  for (const auto& k : kicks) n += k.active();
  for (const auto& s : snares) n += s.active();
  for (const auto& h : closed) n += h.active();
  for (const auto& h : opens) n += h.active();
  return n;
 }
 void render(float* left, float* right, int n) {
  using namespace P;
  // (the constants bring the three drums to about the same loudness with every LEVEL at 0 dB)
  const double kl = .4 * detail::dbToGain(values[KLevel]), sl = .65 * detail::dbToGain(values[SLevel]);
  const double cl = 1.8 * detail::dbToGain(values[HClosedLevel]), ol = 1.8 * detail::dbToGain(values[HOpenLevel]);
  auto pan = [](double p, double& l, double& r) { const double a = (std::clamp(p, -100.0, 100.0) * .01 + 1.0) * .7853981633974483; l = std::cos(a) * 1.4142135623730951; r = std::sin(a) * 1.4142135623730951; };
  double kpl, kpr, spl, spr, hpl, hpr;
  pan(values[KPan], kpl, kpr); pan(values[SPan], spl, spr); pan(values[HPan], hpl, hpr);
  for (int i = 0; i < n; ++i) {
   outSmooth += (outGain - outSmooth) * smooth;
   double k = 0, s = 0, c = 0, o = 0;
   for (auto& v : kicks) k += v.render();
   for (auto& v : snares) s += v.render();
   for (auto& v : closed) c += v.render();
   for (auto& v : opens) o += v.render();
   k *= kl; s *= sl; c *= cl; o *= ol;
   const double h = c + o;
   const double l = (k * kpl + s * spl + h * hpl) * outSmooth, r = (k * kpr + s * spr + h * hpr) * outSmooth;
   left[i] = static_cast<float>(softClip(l));
   right[i] = static_cast<float>(softClip(r));
  }
 }
 static double softClip(double x) {
  const double a = std::abs(x);
  if (a <= .95) return x;
  const double y = .95 + .05 * std::tanh((a - .95) / .05);
  return x < 0 ? -y : y;
 }
private:
 Values values = defaults();
 int voices = 15;
 double sr = 48000, smooth = .001, outGain = .7, outSmooth = .7;
 detail::Rng rng;
 std::array<Kick, 2> kicks;
 std::array<Snare, 2> snares;
 std::array<Hat, 2> closed, opens;
 std::size_t kickAt = 0, snareAt = 0, closedAt = 0, openAt = 0;
};

} // namespace inverso_abismo::forge
