#include "ForgeProcessor.h"
#include "StateRestore.h"
#include "ForgeEditor.h"
#include "DSP/ForgeLevel.h"
#include "DSP/ForgeRender.h"
#include <algorithm>
#include <cmath>

using namespace inverso_abismo::forge;

juce::AudioProcessorValueTreeState::ParameterLayout InversoForgeProcessor::makeParameters() {
 return abismo_ui::makeLayout(specs().data(),P::Count);
}

InversoForgeProcessor::InversoForgeProcessor()
 : AudioProcessor(BusesProperties().withOutput("Output",juce::AudioChannelSet::stereo(),true)),
   apvts(*this,nullptr,"PARAMETERS",makeParameters()) {
 for (std::size_t i=0;i<raw.size();++i) raw[i]=apvts.getRawParameterValue(specs()[i].id);
 seedCounter=static_cast<std::uint32_t>(juce::Time::currentTimeMillis());
}

bool InversoForgeProcessor::isBusesLayoutSupported(const BusesLayout& layout) const {
 return layout.getMainOutputChannelSet()==juce::AudioChannelSet::stereo()
     && layout.getMainInputChannelSet().isDisabled();
}

Values InversoForgeProcessor::currentValues() const {
 Values v{};
 for (std::size_t i=0;i<raw.size();++i) v[i]=raw[i]->load(std::memory_order_relaxed);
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

// ---- programs
int InversoForgeProcessor::getNumPrograms() { return static_cast<int>(presets().size()); }
const juce::String InversoForgeProcessor::getProgramName(int index) {
 if (index<0 || index>=getNumPrograms()) return {};
 return juce::String::fromUTF8(presets()[static_cast<std::size_t>(index)].name);
}
// A program number from the host (re-sent on load or activation, possibly stale) is applied only while nothing
// was edited since the last kit; the preset bar always applies.
void InversoForgeProcessor::setCurrentProgram(int index) {
 if (index<0 || index>=getNumPrograms() || index==currentProgram) return;
 const auto expected=presetValues(static_cast<std::size_t>(currentProgram));
 for (std::size_t i=0;i<static_cast<std::size_t>(P::GenKickStyle);++i) {
  const auto& spec=specs()[i];
  if (std::abs(raw[i]->load()-expected[i])>(spec.max-spec.min)*1e-4f) return; // edited: keep it
 }
 selectProgram(index);
}
void InversoForgeProcessor::selectProgram(int index) {
 if (index<0 || index>=getNumPrograms()) return;
 currentProgram=index;
 const auto values=presetValues(static_cast<std::size_t>(index));
 for (std::size_t i=0;i<static_cast<std::size_t>(P::GenKickStyle);++i) {   // (the generator's own settings are not part of a kit)
  if (auto* param=apvts.getParameter(specs()[i].id)) {
   param->beginChangeGesture();
   param->setValueNotifyingHost(param->convertTo0to1(values[i]));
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
 if (voice<0 || voice>3) return;
 if (auto* param=apvts.getParameter(specs()[static_cast<std::size_t>(params[voice])].id)) {
  param->beginChangeGesture();
  param->setValueNotifyingHost(param->convertTo0to1(static_cast<float>(note)));
  param->endChangeGesture();
 }
 auditionRequest.fetch_or(1<<voice);   // you hear which sound the note now plays
}

// ---- the generator
namespace {
// The parameters a voice owns: what its generator draws, plus its levels.
std::vector<int> ownedParams(int voice) {
 auto p=gen::voiceParams(voice);
 if (voice==gen::KickVoice) p.push_back(P::KLevel);
 else if (voice==gen::SnareVoice) p.push_back(P::SLevel);
 else { p.push_back(P::HClosedLevel); p.push_back(P::HOpenLevel); }
 return p;
}
}

void InversoForgeProcessor::apply(const Values& v,int voices) {
 for (int voice=0;voice<3;++voice) {
  if (!(voices&(1<<voice))) continue;
  for (int p : ownedParams(voice))
   if (auto* param=apvts.getParameter(specs()[static_cast<std::size_t>(p)].id)) {
    param->beginChangeGesture();
    param->setValueNotifyingHost(param->convertTo0to1(v[static_cast<std::size_t>(p)]));
    param->endChangeGesture();
   }
 }
}

void InversoForgeProcessor::remember() {
 if (historyAt+1<static_cast<int>(history.size())) history.resize(static_cast<std::size_t>(historyAt+1));
 history.push_back(currentValues());
 if (history.size()>60) history.erase(history.begin());
 historyAt=static_cast<int>(history.size())-1;
}

static int unlocked(const Values& v,int voices) {
 if (v[P::LockKick]>=.5f) voices&=~1;
 if (v[P::LockSnare]>=.5f) voices&=~2;
 if (v[P::LockHat]>=.5f) voices&=~4;
 return voices;
}

void InversoForgeProcessor::generate(int voices) {
 auto v=currentValues();
 voices=unlocked(v,voices);
 if (!voices) return;
 if (history.empty()) remember();   // the sound you had stays one step back
 int audition=0;
 for (int voice=0;voice<3;++voice) {
  if (!(voices&(1<<voice))) continue;
  const int style=juce::roundToInt(v[static_cast<std::size_t>(voice==0?P::GenKickStyle:voice==1?P::GenSnareStyle:P::GenHatStyle)]);
  gen::generate(v,voice,style,++seedCounter*2654435761u+static_cast<std::uint32_t>(juce::Time::getMillisecondCounter()));
  levelVoice(v,voice);
  if (voice==2) levelVoice(v,3);
  audition|=1<<voice;
 }
 apply(v,voices);
 remember();
 auditionRequest.fetch_or(audition);
}

void InversoForgeProcessor::mutate(int voices) {
 auto v=currentValues();
 voices=unlocked(v,voices);
 if (!voices) return;
 if (history.empty()) remember();
 int audition=0;
 for (int voice=0;voice<3;++voice) {
  if (!(voices&(1<<voice))) continue;
  gen::mutate(v,voice,v[P::MutateAmount]*.01f,++seedCounter*40503u+static_cast<std::uint32_t>(juce::Time::getMillisecondCounter()));
  levelVoice(v,voice);
  if (voice==2) levelVoice(v,3);
  audition|=1<<voice;
 }
 apply(v,voices);
 remember();
 auditionRequest.fetch_or(audition);
}

void InversoForgeProcessor::goBack() {
 if (!canGoBack()) return;
 --historyAt;
 apply(history[static_cast<std::size_t>(historyAt)],7);
 auditionRequest.fetch_or(7);
}
void InversoForgeProcessor::goForward() {
 if (!canGoForward()) return;
 ++historyAt;
 apply(history[static_cast<std::size_t>(historyAt)],7);
 auditionRequest.fetch_or(7);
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
