#pragma once
// FORGE: a kick, a snare and an open/closed hi-hat that you build from scratch. Portable parameter table and
// factory kits (no JUCE). The synthesis is in ForgeEngine.h, the generator that draws new sounds in ForgeGenerator.h.
// IDs are part of saved sessions: never rename or reorder meaning, only append.
#include "AbismoParams.h"
#include <array>
#include <cstddef>
#include <vector>

namespace inverso_abismo::forge {

using inverso_abismo::Kind;
using inverso_abismo::ParamSpec;

namespace P {
enum : int {
 // global
 VelSens, Variation, Output,
 // kick
 KTune, KSweep, KSweepTime, KBody, KDecay, KPunch, KClick, KClickTone, KDriveType, KDrive, KTone, KLevel, KPan,
 // snare
 STune, SDrop, SDropTime, SBody, SBodyDecay, SOvertone, SRatio, SNoise, SNoiseDecay, SNoiseColor, SNoiseBand,
 SSnap, SDriveType, SDrive, STone, SLevel, SPan,
 // hi-hat: closed and open share the sound and differ in length
 HTune, HMetal, HFreq, HQ, HHighpass, HClosedDecay, HOpenDecay, HShape, HRing, HDrive, HTone,
 HClosedLevel, HOpenLevel, HPan, HChoke,
 // the generator's own settings (the style of each voice, which voices are locked, how far MUTATE goes)
 GenKickStyle, GenSnareStyle, GenHatStyle, LockKick, LockSnare, LockHat, MutateAmount,
 // the MIDI notes that play the four sounds (a kit never changes them)
 KickNote, SnareNote, ClosedNote, OpenNote,
 Count
};
}

// General MIDI drum notes are the default: kick 36 (and 35), snare 38 (and 37, 40), closed hat 42 (and 44), open hat 46.
// The four notes can be set (NOTE_KICK and the others); the GM neighbours keep playing the same sounds.
constexpr int kickNote = 36, snareNote = 38, closedNote = 42, openNote = 46;

inline const std::array<ParamSpec, P::Count>& specs() {
 static const std::array<ParamSpec, P::Count> table = [] {
  std::array<ParamSpec, P::Count> t{};
  auto at = [&](int p, ParamSpec s) { t[static_cast<std::size_t>(p)] = s; };
  using namespace P;
  const char* drive = "Soft|Hard|Fold";
  at(VelSens, {"VEL_SENS","Velocity",0,100,70,0,.01f,Kind::Float,nullptr,"%"});
  at(Variation, {"VARIATION","Variation: how much each hit differs",0,100,12,0,.01f,Kind::Float,nullptr,"%"});
  at(Output, {"OUTPUT","Output",-36,6,-3,0,.01f,Kind::Float,nullptr,"dB"});

  at(KTune, {"K_TUNE","Kick pitch",30,120,50,55,.01f,Kind::Float,nullptr,"Hz"});
  at(KSweep, {"K_SWEEP","Kick pitch sweep: how far above the pitch it starts",0,72,30,0,.01f,Kind::Float,nullptr,"st"});
  at(KSweepTime, {"K_SWEEP_TIME","Kick sweep time",3,400,45,40,.1f,Kind::Float,nullptr,"ms"});
  at(KBody, {"K_BODY","Kick body: sine, triangle, square",0,100,10,0,.01f,Kind::Float,nullptr,"%"});
  at(KDecay, {"K_DECAY","Kick decay",50,2500,420,400,.1f,Kind::Float,nullptr,"ms"});
  at(KPunch, {"K_PUNCH","Kick punch",0,100,40,0,.01f,Kind::Float,nullptr,"%"});
  at(KClick, {"K_CLICK","Kick click",0,100,30,0,.01f,Kind::Float,nullptr,"%"});
  at(KClickTone, {"K_CLICK_TONE","Kick click tone",400,9000,3000,2500,.1f,Kind::Float,nullptr,"Hz"});
  at(KDriveType, {"K_DRIVE_TYPE","Kick drive type",0,2,0,0,1,Kind::Choice,drive,""});
  at(KDrive, {"K_DRIVE","Kick drive",0,100,20,0,.01f,Kind::Float,nullptr,"%"});
  at(KTone, {"K_TONE","Kick tone (low-pass)",100,22000,12000,2500,.1f,Kind::Float,nullptr,"lpf"});
  at(KLevel, {"K_LEVEL","Kick level",-36,6,0,0,.01f,Kind::Float,nullptr,"dB"});
  at(KPan, {"K_PAN","Kick pan",-100,100,0,0,.01f,Kind::Float,nullptr,"pan"});

  at(STune, {"S_TUNE","Snare pitch",100,500,190,220,.01f,Kind::Float,nullptr,"Hz"});
  at(SDrop, {"S_DROP","Snare pitch drop",0,36,12,0,.01f,Kind::Float,nullptr,"st"});
  at(SDropTime, {"S_DROP_TIME","Snare drop time",3,200,25,0,.1f,Kind::Float,nullptr,"ms"});
  at(SBody, {"S_BODY","Snare body",0,100,70,0,.01f,Kind::Float,nullptr,"%"});
  at(SBodyDecay, {"S_BODY_DECAY","Snare body decay",20,800,140,0,.1f,Kind::Float,nullptr,"ms"});
  at(SOvertone, {"S_OVERTONE","Snare overtone",0,100,35,0,.01f,Kind::Float,nullptr,"%"});
  at(SRatio, {"S_RATIO","Snare overtone ratio",1.2f,3.5f,1.6f,0,.001f,Kind::Float,nullptr,"knob"});
  at(SNoise, {"S_NOISE","Snare noise",0,100,70,0,.01f,Kind::Float,nullptr,"%"});
  at(SNoiseDecay, {"S_NOISE_DECAY","Snare noise decay",20,1200,190,250,.1f,Kind::Float,nullptr,"ms"});
  at(SNoiseColor, {"S_NOISE_COLOR","Snare noise colour (high-pass)",300,14000,4500,3000,.1f,Kind::Float,nullptr,"Hz"});
  at(SNoiseBand, {"S_NOISE_BAND","Snare noise narrowness",0,100,20,0,.01f,Kind::Float,nullptr,"%"});
  at(SSnap, {"S_SNAP","Snare snap",0,100,35,0,.01f,Kind::Float,nullptr,"%"});
  at(SDriveType, {"S_DRIVE_TYPE","Snare drive type",0,2,0,0,1,Kind::Choice,drive,""});
  at(SDrive, {"S_DRIVE","Snare drive",0,100,15,0,.01f,Kind::Float,nullptr,"%"});
  at(STone, {"S_TONE","Snare tone (low-pass)",200,22000,14000,3000,.1f,Kind::Float,nullptr,"lpf"});
  at(SLevel, {"S_LEVEL","Snare level",-36,6,0,0,.01f,Kind::Float,nullptr,"dB"});
  at(SPan, {"S_PAN","Snare pan",-100,100,0,0,.01f,Kind::Float,nullptr,"pan"});

  at(HTune, {"H_TUNE","Hat pitch",80,900,205,250,.01f,Kind::Float,nullptr,"Hz"});
  at(HMetal, {"H_METAL","Hat metal against noise",0,100,65,0,.01f,Kind::Float,nullptr,"%"});
  at(HFreq, {"H_FREQ","Hat band centre",2000,16000,8000,7000,.1f,Kind::Float,nullptr,"Hz"});
  at(HQ, {"H_Q","Hat band narrowness",0,100,25,0,.01f,Kind::Float,nullptr,"%"});
  at(HHighpass, {"H_HIGHPASS","Hat high-pass",500,12000,5000,4000,.1f,Kind::Float,nullptr,"Hz"});
  at(HClosedDecay, {"H_CLOSED_DECAY","Closed hat decay",8,300,55,60,.1f,Kind::Float,nullptr,"ms"});
  at(HOpenDecay, {"H_OPEN_DECAY","Open hat decay",100,2500,450,500,.1f,Kind::Float,nullptr,"ms"});
  at(HShape, {"H_SHAPE","Hat decay shape: smooth to gated",0,100,40,0,.01f,Kind::Float,nullptr,"%"});
  at(HRing, {"H_RING","Hat ring: a slower tail",0,100,30,0,.01f,Kind::Float,nullptr,"%"});
  at(HDrive, {"H_DRIVE","Hat drive",0,100,10,0,.01f,Kind::Float,nullptr,"%"});
  at(HTone, {"H_TONE","Hat tone (low-pass)",1000,22000,20000,6000,.1f,Kind::Float,nullptr,"lpf"});
  at(HClosedLevel, {"H_CLOSED_LEVEL","Closed hat level",-36,6,0,0,.01f,Kind::Float,nullptr,"dB"});
  at(HOpenLevel, {"H_OPEN_LEVEL","Open hat level",-36,6,0,0,.01f,Kind::Float,nullptr,"dB"});
  at(HPan, {"H_PAN","Hat pan",-100,100,15,0,.01f,Kind::Float,nullptr,"pan"});
  at(HChoke, {"H_CHOKE","A closed hat cuts the open one",0,1,1,0,1,Kind::Bool,nullptr,""});
  at(GenKickStyle, {"GEN_KICK_STYLE","Kick style for the generator",0,7,0,0,1,Kind::Choice,"Any|808 Deep|Punchy|Tight|Boomy|Click|Lo-fi|Hard",""});
  at(GenSnareStyle, {"GEN_SNARE_STYLE","Snare style for the generator",0,7,0,0,1,Kind::Choice,"Any|Tight|Fat|Crack|Tonal|Noisy|Lo-fi|Electro",""});
  at(GenHatStyle, {"GEN_HAT_STYLE","Hat style for the generator",0,7,0,0,1,Kind::Choice,"Any|Tight|Sizzle|Dark|Bright|Metallic|Lo-fi|Open wash",""});
  at(LockKick, {"LOCK_KICK","Keep the kick when generating",0,1,0,0,1,Kind::Bool,nullptr,""});
  at(LockSnare, {"LOCK_SNARE","Keep the snare when generating",0,1,0,0,1,Kind::Bool,nullptr,""});
  at(LockHat, {"LOCK_HAT","Keep the hats when generating",0,1,0,0,1,Kind::Bool,nullptr,""});
  at(MutateAmount, {"MUTATE_AMOUNT","How far MUTATE moves a sound",0,100,25,0,.01f,Kind::Float,nullptr,"%"});
  at(KickNote, {"NOTE_KICK","MIDI note of the kick",0,127,36,0,1,Kind::Int,nullptr,""});
  at(SnareNote, {"NOTE_SNARE","MIDI note of the snare",0,127,38,0,1,Kind::Int,nullptr,""});
  at(ClosedNote, {"NOTE_CLOSED","MIDI note of the closed hat",0,127,42,0,1,Kind::Int,nullptr,""});
  at(OpenNote, {"NOTE_OPEN","MIDI note of the open hat",0,127,46,0,1,Kind::Int,nullptr,""});
  return t;
 }();
 return table;
}

using Values = std::array<float, P::Count>;
inline Values defaults() {
 Values v{};
 for (std::size_t i = 0; i < v.size(); ++i) v[i] = specs()[i].def;
 return v;
}

struct PresetValue { int param; float value; };
struct Preset { const char* name; PresetValue values[56]; };

// Factory kits, "Category/Name". LEVELs are set by measurement (Tools/calibrate_forge_presets.py): each voice
// plays at about the same loudness.
inline const std::array<Preset, 14>& presets() {
 using namespace P;
 static const std::array<Preset, 14> table{{
  {"Classic/808 Box", {{KTune,48},{KSweep,26},{KSweepTime,60},{KBody,5},{KDecay,900},{KPunch,20},{KClick,12},{KDrive,10},
    {STune,180},{SDrop,8},{SBody,60},{SBodyDecay,180},{SNoise,55},{SNoiseDecay,200},{SNoiseColor,3000},{SSnap,20},{SOvertone,25},
    {HTune,205},{HMetal,82},{HFreq,9000},{HClosedDecay,40},{HOpenDecay,520},{HRing,25},{KLevel,-3.1},{SLevel,-1.5},{HClosedLevel,-2.9},{HOpenLevel,-13.6},{-1,0}}},
  {"Classic/909 Floor", {{KTune,55},{KSweep,36},{KSweepTime,30},{KBody,30},{KDecay,380},{KPunch,70},{KClick,55},{KClickTone,3800},{KDriveType,2},{KDrive,30},
    {STune,205},{SDrop,14},{SBody,80},{SBodyDecay,110},{SNoise,85},{SNoiseDecay,150},{SNoiseColor,5500},{SSnap,55},{SOvertone,45},
    {HTune,230},{HMetal,72},{HFreq,10000},{HClosedDecay,45},{HOpenDecay,380},{HShape,55},{KLevel,0.4},{SLevel,-1.5},{HClosedLevel,-4.4},{HOpenLevel,-13.6},{-1,0}}},
  {"Classic/Electro Pop", {{KTune,60},{KSweep,32},{KSweepTime,35},{KBody,15},{KDecay,300},{KPunch,60},{KClick,45},{KDrive,25},
    {STune,230},{SDrop,10},{SBody,75},{SBodyDecay,130},{SNoise,60},{SNoiseDecay,170},{SNoiseColor,4000},{SSnap,45},{SOvertone,55},{SRatio,1.9f},
    {HTune,260},{HMetal,60},{HFreq,9500},{HClosedDecay,50},{HOpenDecay,420},{KLevel,-0.9},{SLevel,-1.0},{HClosedLevel,-6.7},{HOpenLevel,-15.7},{-1,0}}},
  {"Deep/Sub Floor", {{KTune,38},{KSweep,14},{KSweepTime,90},{KBody,0},{KDecay,1500},{KPunch,25},{KClick,6},{KClickTone,1800},{KTone,6000},
    {STune,160},{SDrop,6},{SBody,65},{SBodyDecay,220},{SNoise,40},{SNoiseDecay,250},{SNoiseColor,2200},{SSnap,10},{STone,9000},
    {HTune,180},{HMetal,55},{HFreq,6500},{HClosedDecay,70},{HOpenDecay,600},{HTone,12000},{KLevel,-4.9},{SLevel,-1.4},{HClosedLevel,-7.4},{HOpenLevel,-16.1},{-1,0}}},
  {"Deep/Dub Chord Room", {{KTune,44},{KSweep,18},{KSweepTime,70},{KBody,10},{KDecay,700},{KPunch,15},{KClick,8},{KTone,5000},
    {STune,175},{SDrop,5},{SBody,50},{SBodyDecay,260},{SNoise,50},{SNoiseDecay,320},{SNoiseColor,2600},{SNoiseBand,35},{SSnap,8},{STone,7000},
    {HTune,170},{HMetal,50},{HFreq,5500},{HQ,40},{HClosedDecay,80},{HOpenDecay,800},{HTone,9000},{KLevel,-3.6},{SLevel,-1.7},{HClosedLevel,-9.0},{HOpenLevel,-19.1},{-1,0}}},
  {"Punch/Tight Techno", {{KTune,56},{KSweep,40},{KSweepTime,22},{KBody,20},{KDecay,230},{KPunch,85},{KClick,50},{KClickTone,4500},{KDriveType,1},{KDrive,45},
    {STune,260},{SDrop,16},{SBody,45},{SBodyDecay,70},{SNoise,75},{SNoiseDecay,90},{SNoiseColor,6500},{SSnap,60},{SNoiseBand,40},
    {HTune,300},{HMetal,75},{HFreq,11000},{HHighpass,7000},{HClosedDecay,30},{HOpenDecay,260},{HShape,70},{KLevel,-2.0},{SLevel,-0.1},{HClosedLevel,-3.3},{HOpenLevel,-11.3},{-1,0}}},
  {"Punch/Rock Room", {{KTune,64},{KSweep,28},{KSweepTime,28},{KBody,35},{KDecay,260},{KPunch,75},{KClick,60},{KClickTone,2800},{KDrive,35},
    {STune,215},{SDrop,6},{SBody,90},{SBodyDecay,170},{SNoise,80},{SNoiseDecay,230},{SNoiseColor,3500},{SSnap,50},{SOvertone,40},{SRatio,2.1f},
    {HTune,240},{HMetal,50},{HFreq,8500},{HClosedDecay,60},{HOpenDecay,520},{KLevel,-0.6},{SLevel,-3.5},{HClosedLevel,-8.3},{HOpenLevel,-17.3},{-1,0}}},
  {"Trap/Long 808", {{KTune,42},{KSweep,20},{KSweepTime,120},{KBody,0},{KDecay,2000},{KPunch,10},{KClick,10},{KDrive,35},{KDriveType,0},
    {STune,240},{SDrop,3},{SBody,30},{SBodyDecay,60},{SNoise,90},{SNoiseDecay,130},{SNoiseColor,7000},{SSnap,50},{SNoiseBand,30},
    {HTune,320},{HMetal,60},{HFreq,12000},{HHighpass,8000},{HClosedDecay,22},{HOpenDecay,300},{HShape,65},{HRing,15},{KLevel,-8.6},{SLevel,-1.2},{HClosedLevel,-2.8},{HOpenLevel,-13.5},{-1,0}}},
  {"Lo-fi/Dusty Tape", {{KTune,52},{KSweep,24},{KSweepTime,50},{KBody,25},{KDecay,320},{KPunch,35},{KClick,15},{KDrive,55},{KTone,4500},
    {STune,185},{SDrop,9},{SBody,70},{SBodyDecay,120},{SNoise,65},{SNoiseDecay,160},{SNoiseColor,2200},{SSnap,25},{SDrive,50},{STone,5500},
    {HTune,190},{HMetal,45},{HFreq,6000},{HHighpass,3000},{HClosedDecay,60},{HOpenDecay,380},{HDrive,40},{HTone,7000},{KLevel,-3.4},{SLevel,-3.0},{HClosedLevel,-9.6},{HOpenLevel,-17.8},{-1,0}}},
  {"Lo-fi/Cardboard", {{KTune,66},{KSweep,30},{KSweepTime,25},{KBody,70},{KDecay,160},{KPunch,50},{KClick,40},{KClickTone,1800},{KDriveType,1},{KDrive,50},{KTone,3500},
    {STune,300},{SDrop,5},{SBody,55},{SBodyDecay,60},{SNoise,70},{SNoiseDecay,100},{SNoiseColor,1800},{SNoiseBand,55},{SSnap,30},{SDrive,45},{STone,4000},
    {HTune,150},{HMetal,35},{HFreq,4500},{HQ,45},{HClosedDecay,45},{HOpenDecay,300},{HDrive,35},{HTone,5000},{KLevel,-1.9},{SLevel,-1.2},{HClosedLevel,-7.8},{HOpenLevel,-16.1},{-1,0}}},
  {"Industrial/Scrap Kit", {{KTune,46},{KSweep,48},{KSweepTime,40},{KBody,60},{KDecay,520},{KPunch,60},{KClick,70},{KClickTone,5500},{KDriveType,2},{KDrive,75},
    {STune,280},{SDrop,20},{SBody,50},{SBodyDecay,140},{SNoise,85},{SNoiseDecay,260},{SNoiseColor,6000},{SNoiseBand,50},{SSnap,70},{SOvertone,70},{SRatio,2.7f},{SDriveType,2},{SDrive,55},
    {HTune,420},{HMetal,100},{HFreq,12000},{HQ,55},{HHighpass,8000},{HClosedDecay,35},{HOpenDecay,700},{HShape,30},{HRing,60},{HDrive,45},{KLevel,-4.0},{SLevel,-7.3},{HClosedLevel,-12.1},{HOpenLevel,-24.9},{-1,0}}},
  {"Soft/Brush Room", {{KTune,70},{KSweep,16},{KSweepTime,40},{KBody,40},{KDecay,200},{KPunch,15},{KClick,10},{KClickTone,1500},{KTone,3500},
    {STune,215},{SDrop,3},{SBody,25},{SBodyDecay,90},{SNoise,60},{SNoiseDecay,280},{SNoiseColor,3000},{SNoiseBand,10},{SSnap,5},{STone,8000},{SOvertone,15},
    {HTune,160},{HMetal,30},{HFreq,7000},{HHighpass,3500},{HClosedDecay,70},{HOpenDecay,650},{HShape,10},{HTone,10000},{KLevel,1.2},{SLevel,1.6},{HClosedLevel,-9.1},{HOpenLevel,-18.5},{-1,0}}},
  {"Metal/Click Machine", {{KTune,52},{KSweep,44},{KSweepTime,18},{KBody,45},{KDecay,200},{KPunch,90},{KClick,90},{KClickTone,6500},{KDriveType,1},{KDrive,55},
    {STune,310},{SDrop,18},{SBody,55},{SBodyDecay,65},{SNoise,70},{SNoiseDecay,110},{SNoiseColor,7500},{SSnap,80},{SNoiseBand,30},{SOvertone,50},{SRatio,2.3f},
    {HTune,360},{HMetal,85},{HFreq,13000},{HHighpass,9000},{HClosedDecay,26},{HOpenDecay,340},{HShape,80},{KLevel,-1.6},{SLevel,0.4},{HClosedLevel,-2.7},{HOpenLevel,-10.9},{-1,0}}},
  {"Tonal/Tom Machine", {{KTune,75},{KSweep,22},{KSweepTime,80},{KBody,0},{KDecay,600},{KPunch,30},{KClick,12},{KClickTone,2000},{KTone,6500},
    {STune,150},{SDrop,10},{SDropTime,60},{SBody,95},{SBodyDecay,380},{SOvertone,60},{SRatio,1.5f},{SNoise,15},{SNoiseDecay,120},{SNoiseColor,2500},{SSnap,15},{STone,9000},
    {HTune,130},{HMetal,70},{HFreq,3500},{HQ,60},{HHighpass,1500},{HClosedDecay,90},{HOpenDecay,900},{HShape,20},{HRing,70},{KLevel,-4.1},{SLevel,-4.9},{HClosedLevel,-13.4},{HOpenLevel,-23.3},{-1,0}}},
 }};
 return table;
}

inline Values presetValues(std::size_t index) {
 Values v = defaults();
 if (index >= presets().size()) return v;
 for (const auto& pv : presets()[index].values) {
  if (pv.param < 0) break;
  v[static_cast<std::size_t>(pv.param)] = pv.value;
 }
 return v;
}

// ---- one plugin for each piece: the same table, each plugin showing only its own parameters
enum class Piece { Kick = 0, Snare = 1, Hats = 2 };
constexpr int numPieces = 3;
inline const char* pieceName(Piece p) { return p == Piece::Kick ? "KICK" : p == Piece::Snare ? "SNARE" : "HATS"; }
// Voice numbers of the engine (0 kick, 1 snare, 2 closed hat, 3 open hat) that a piece plays, as a bit mask.
inline int voiceMask(Piece p) { return p == Piece::Kick ? 1 : p == Piece::Snare ? 2 : 12; }

inline std::vector<int> paramsOf(Piece piece) {
 using namespace P;
 std::vector<int> r{VelSens, Variation, Output};
 auto span = [&](int a, int b) { for (int i = a; i <= b; ++i) r.push_back(i); };
 switch (piece) {
  case Piece::Kick: span(KTune, KPan); r.push_back(GenKickStyle); r.push_back(MutateAmount); r.push_back(KickNote); break;
  case Piece::Snare: span(STune, SPan); r.push_back(GenSnareStyle); r.push_back(MutateAmount); r.push_back(SnareNote); break;
  case Piece::Hats: span(HTune, HChoke); r.push_back(GenHatStyle); r.push_back(MutateAmount); r.push_back(ClosedNote); r.push_back(OpenNote); break;
 }
 return r;
}

// The table of one plugin: its parameters in order, with the defaults of the first kit.
struct Layout {
 std::vector<ParamSpec> specs;        // only this plugin's parameters
 std::vector<int> global;             // specs[i] is specs()[global[i]]
 std::array<int, P::Count> local{};   // global -> index in specs, -1 if the plugin does not have it
 Values defaults{};                   // every global parameter: the start state (the first kit applied)
};
inline const Layout& layout(Piece piece) {
 static const std::array<Layout, numPieces> all = [] {
  std::array<Layout, numPieces> t;
  for (int k = 0; k < numPieces; ++k) {
   auto& l = t[static_cast<std::size_t>(k)];
   l.defaults = presetValues(0);
   l.local.fill(-1);
   for (int g : paramsOf(static_cast<Piece>(k))) {
    ParamSpec sp = specs()[static_cast<std::size_t>(g)];
    sp.def = l.defaults[static_cast<std::size_t>(g)];
    l.local[static_cast<std::size_t>(g)] = static_cast<int>(l.specs.size());
    l.specs.push_back(sp);
    l.global.push_back(g);
   }
  }
  return t;
 }();
 return all[static_cast<std::size_t>(piece)];
}

} // namespace inverso_abismo::forge
