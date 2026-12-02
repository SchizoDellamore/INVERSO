#include "ForgeProcessor.h"
#include "StateRestore.h"
#include "ForgeEditor.h"
#include "DSP/ForgeLevel.h"
#include "DSP/ForgeRender.h"
#include <algorithm>
#include <cmath>

using namespace inverso_abismo::forge;

juce::AudioProcessorValueTreeState::ParameterLayout InversoForgeProcessor::makeParameters() {
 return abismo_ui::makeLayout(layout().specs.data(),static_cast<int>(layout().specs.size()));
}

InversoForgeProcessor::InversoForgeProcessor()
 : AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
   apvts(*this,nullptr,"PARAMETERS",makeParameters()) {
 raw.resize(layout().specs.size());
 for (std::size_t i=0;i<raw.size();++i) raw[i]=apvts.getRawParameterValue(layout().specs[i].id);
 engine.setVoices(voices);
 seedCounter=static_cast<std::uint32_t>(juce::Time::currentTimeMillis());
}

bool InversoForgeProcessor::isBusesLayoutSupported(const BusesLayout& layoutOfBuses) const {
 return layoutOfBuses.getMainOutputChannelSet()==juce::AudioChannelSet::stereo()
     && layoutOfBuses.getMainInputChannelSet().isDisabled();
}

Values InversoForgeProcessor::currentValues() const {
 Values v=layout().defaults;
 for (std::size_t i=0;i<raw.size();++i) v[static_cast<std::size_t>(layout().global[i])]=raw[i]->load(std::memory_order_relaxed);
 return v;
}

void InversoForgeProcessor::prepareToPlay(double sampleRate,int) {
 engine.setValues(currentValues());
 engine.prepare(sampleRate);
 prepared=true;
 outputPeak.store(0.f);
}

void InversoForgeProcessor::releaseResources() { prepared=false; }

void InversoForgeProcessor::processBlock(juce::AudioBuffer<float>& audio,juce::MidiBuffer& midi) {
 juce::ScopedNoDenormals noDenormals;
 const int samples=audio.getNumSamples();
 if (!prepared || audio.getNumChannels()<2) { audio.clear(); return; }
 engine.setValues(currentValues());
 if (const int requested=auditionRequest.exchange(0))
  for (int voice=0;voice<4;++voice) if (requested&(1<<voice)) engine.trigger(voice,.9f);
 auto* left=audio.getWritePointer(0);
 auto* right=audio.getWritePointer(1);
 // Split the block at each MIDI event so hits start sample-accurately.
 int position=0;
 for (const auto metadata : midi) {
  const int at=std::clamp(metadata.samplePosition,0,samples);
  if (at>position) { engine.render(left+position,right+position,at-position); position=at; }
  const auto m=metadata.getMessage();
  midiLearn.handle(m);
  if (m.isNoteOn()) {
   if (const int lv=learnVoice.load(); lv>=0) { learnedNote.store(m.getNoteNumber()|(lv<<8)); learnVoice.store(-1); }
   else engine.noteOn(m.getNoteNumber(),m.getFloatVelocity());
  }
  else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allSoundOff();
 }
 if (position<samples) engine.render(left+position,right+position,samples-position);
 for (int c=2;c<audio.getNumChannels();++c) audio.clear(c,0,samples);
 float peak=0.f;
 for (int i=0;i<samples;++i) peak=std::max({peak,std::abs(left[i]),std::abs(right[i])});
 outputPeak.store(std::max(peak,outputPeak.load(std::memory_order_relaxed)*.9f),std::memory_order_relaxed);
 voicesSounding.store(engine.activeVoices(),std::memory_order_relaxed);
}

// ---- programs: the factory kits, each plugin taking its own piece of them
int InversoForgeProcessor::getNumPrograms() { return static_cast<int>(presets().size()); }
const juce::String InversoForgeProcessor::getProgramName(int index) {
 if (index<0 || index>=getNumPrograms()) return {};
 return juce::String::fromUTF8(presets()[static_cast<std::size_t>(index)].name);
}
// The parameters a kit sets (not the generator's own settings and not the notes).
static bool inKit(int global) { return global<P::GenKickStyle; }

// A program number from the host (re-sent on load or activation, possibly stale) is applied only while nothing
// was edited since the last kit; the preset bar always applies.
void InversoForgeProcessor::setCurrentProgram(int index) {
 if (index<0 || index>=getNumPrograms() || index==currentProgram) return;
 const auto expected=presetValues(static_cast<std::size_t>(currentProgram));
 for (std::size_t i=0;i<raw.size();++i) {
  const int g=layout().global[i];
  if (!inKit(g)) continue;
  const auto& spec=layout().specs[i];
  if (std::abs(raw[i]->load()-expected[static_cast<std::size_t>(g)])>(spec.max-spec.min)*1e-4f) return; // edited: keep it
 }
 selectProgram(index);
}
void InversoForgeProcessor::selectProgram(int index) {
 if (index<0 || index>=getNumPrograms()) return;
 currentProgram=index;
 const auto values=presetValues(static_cast<std::size_t>(index));
 for (std::size_t i=0;i<raw.size();++i) {
  const int g=layout().global[i];
  if (!inKit(g)) continue;
  if (auto* param=apvts.getParameter(layout().specs[i].id)) {
   param->beginChangeGesture();
   param->setValueNotifyingHost(param->convertTo0to1(values[static_cast<std::size_t>(g)]));
   param->endChangeGesture();
  }
 }
 history.clear(); historyAt=-1;
 updateHostDisplay(ChangeDetails().withProgramChanged(true));
}

// ---- state
void InversoForgeProcessor::getStateInformation(juce::MemoryBlock& dest) {
 auto state=apvts.copyState();
 midiLearn.save(state);
 state.setProperty("program",currentProgram,nullptr);
 if (auto xml=state.createXml()) copyXmlToBinary(*xml,dest);
}
void InversoForgeProcessor::setStateInformation(const void* data,int size) {
 auto xml=getXmlFromBinary(data,size);
 if (xml && xml->hasTagName(apvts.state.getType())) {
  auto state=juce::ValueTree::fromXml(*xml);
  currentProgram=juce::jlimit(0,getNumPrograms()-1,static_cast<int>(state.getProperty("program",0)));
  apvts.replaceState(state);
  restoreEveryParameter(apvts);
  midiLearn.load(state);
  history.clear(); historyAt=-1;
 }
}

void InversoForgeProcessor::flushLearn() {
 const int got=learnedNote.exchange(-1);
 if (got<0) return;
 const int voice=got>>8, note=got&127;
 static const int params[4]={P::KickNote,P::SnareNote,P::ClosedNote,P::OpenNote};
 if (voice<0 || voice>3 || !(voices&(1<<voice))) return;
 if (auto* param=apvts.getParameter(specs()[static_cast<std::size_t>(params[voice])].id)) {
  param->beginChangeGesture();
  param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(note)));
  param->endChangeGesture();
 }
 auditionRequest.fetch_or(1<<voice);   // you hear which sound the note now plays
}

// ---- the generator
namespace {
// The voice that is played to hear this piece: the kick, the snare, the closed hat.
constexpr int auditionBit = InversoForgeProcessor::piece == Piece::Kick ? 1 : InversoForgeProcessor::piece == Piece::Snare ? 2 : 4;
// The generator voice of this piece (0 kick, 1 snare, 2 hats).
constexpr int generatorVoice() { return static_cast<int>(InversoForgeProcessor::piece); }
// Its parameters: what the generator draws, plus its levels.
std::vector<int> ownedParams() {
 const int voice=generatorVoice();
 auto p=gen::voiceParams(voice);
 if (voice==gen::KickVoice) p.push_back(P::KLevel);
 else if (voice==gen::SnareVoice) p.push_back(P::SLevel);
 else { p.push_back(P::HClosedLevel); p.push_back(P::HOpenLevel); }
 return p;
}
}

void InversoForgeProcessor::apply(const Values& v) {
 for (int p : ownedParams())
  if (auto* param=apvts.getParameter(specs()[static_cast<std::size_t>(p)].id)) {
   param->beginChangeGesture();
   param->setValueNotifyingHost(param->convertTo0to1(v[static_cast<std::size_t>(p)]));
   param->endChangeGesture();
  }
}

void InversoForgeProcessor::remember() {
 if (historyAt+1<static_cast<int>(history.size())) history.resize(static_cast<std::size_t>(historyAt+1));
 history.push_back(currentValues());
 if (history.size()>60) history.erase(history.begin());
 historyAt=static_cast<int>(history.size())-1;
}

void InversoForgeProcessor::generate() {
 auto v=currentValues();
 if (history.empty()) remember();   // the sound you had stays one step back
 const int voice=generatorVoice();
 const int styleParam=voice==0?P::GenKickStyle:voice==1?P::GenSnareStyle:P::GenHatStyle;
 gen::generate(v,voice,juce::roundToInt(v[static_cast<std::size_t>(styleParam)]),++seedCounter*2654435761u+static_cast<std::uint32_t>(juce::Time::getMillisecondCounter()));
 levelVoice(v,voice);
 if (voice==2) levelVoice(v,3);
 apply(v);
 remember();
 auditionRequest.fetch_or(auditionBit);
}

void InversoForgeProcessor::mutate() {
 auto v=currentValues();
 if (history.empty()) remember();
 const int voice=generatorVoice();
 gen::mutate(v,voice,v[P::MutateAmount]*.01f,++seedCounter*40503u+static_cast<std::uint32_t>(juce::Time::getMillisecondCounter()));
 levelVoice(v,voice);
 if (voice==2) levelVoice(v,3);
 apply(v);
 remember();
 auditionRequest.fetch_or(auditionBit);
}

void InversoForgeProcessor::goBack() {
 if (!canGoBack()) return;
 --historyAt;
 apply(history[static_cast<std::size_t>(historyAt)]);
 auditionRequest.fetch_or(auditionBit);
}
void InversoForgeProcessor::goForward() {
 if (!canGoForward()) return;
 ++historyAt;
 apply(history[static_cast<std::size_t>(historyAt)]);
 auditionRequest.fetch_or(auditionBit);
}

juce::File InversoForgeProcessor::exportSounds(juce::File folder) {
 if (folder==juce::File())
  folder=juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("INVERSO").getChildFile("FORGE").getChildFile("Exports")
         .getChildFile(juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S"));
 if (!folder.createDirectory()) return {};
 static const char* names[4]={"Kick","Snare","Hat closed","Hat open"};
 const double rate=getSampleRate()>0.0?getSampleRate():48000.0;
 const auto v=currentValues();
 for (int voice=0;voice<4;++voice) {
  if (!(voices&(1<<voice))) continue;
  const auto hit=renderHit(v,voice,rate,voice==3?8.0:6.0,true);
  if (hit.l.size()<2) return {};
  const auto file=folder.getChildFile(juce::String(names[voice])+".wav");
  file.deleteFile();
  std::unique_ptr<juce::OutputStream> stream(file.createOutputStream().release());
  if (!stream) return {};
  juce::WavAudioFormat wav;
  auto writer=wav.createWriterFor(stream,juce::AudioFormatWriterOptions{}.withSampleRate(rate).withNumChannels(2).withBitsPerSample(24));
  if (!writer) return {};
  juce::AudioBuffer<float> buffer(2,static_cast<int>(hit.l.size()));
  buffer.copyFrom(0,0,hit.l.data(),buffer.getNumSamples());
  buffer.copyFrom(1,0,hit.r.data(),buffer.getNumSamples());
  if (!writer->writeFromAudioSampleBuffer(buffer,0,buffer.getNumSamples())) return {};
 }
 return folder;
}

juce::AudioProcessorEditor* InversoForgeProcessor::createEditor(){return new InversoForgeEditor(*this);}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new InversoForgeProcessor();}
