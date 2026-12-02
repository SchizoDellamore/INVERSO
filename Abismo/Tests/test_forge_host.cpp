#include "../Source/ForgeProcessor.h"
#include <JuceHeader.h>
#include "StateRoundTrip.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

static void verify(bool okay,const char* message){
 if(!okay){std::fprintf(stderr,"HOST SMOKE FAILED: %s\n",message);std::exit(1);}
}
static void param(InversoForgeProcessor& p,const char* name,float value){
 auto* raw=dynamic_cast<juce::RangedAudioParameter*>(p.apvts.getParameter(name));
 verify(raw!=nullptr,"missing parameter");
 raw->setValueNotifyingHost(raw->convertTo0to1(value));
}
static float get(InversoForgeProcessor& p,const char* name){ return p.apvts.getRawParameterValue(name)->load(); }
// Plays a note at an offset inside the first block, across host block sizes; returns the RMS of two seconds.
static float play(InversoForgeProcessor& p,int sr,int blockSize,int note){
 double sum=0.0;long count=0;
 const int total=sr*2;
 for(int done=0;done<total;done+=blockSize){
  juce::AudioBuffer<float> block(2,blockSize);
  block.clear();
  juce::MidiBuffer midi;
  if(done==0) midi.addEvent(juce::MidiMessage::noteOn(1,note,.9f),std::min(blockSize-1,7));
  p.processBlock(block,midi);
  for(int c=0;c<2;++c)for(int i=0;i<blockSize;++i){
   const float x=block.getSample(c,i);
   verify(std::isfinite(x),"non-finite output");
   verify(std::abs(x)<=1.f,"output above 0 dBFS");
   sum+=x*x;++count;
  }
 }
 return static_cast<float>(std::sqrt(sum/static_cast<double>(count)));
}
static float blockRms(InversoForgeProcessor& p,int n){
 juce::AudioBuffer<float> block(2,n); block.clear();
 juce::MidiBuffer none;
 p.processBlock(block,none);
 return block.getRMSLevel(0,0,n);
}

int main(){
 juce::ScopedJuceInitialiser_GUI init;
 { InversoForgeProcessor rt; if (!stateRoundTrip(rt, "forge")) return 1; }
 InversoForgeProcessor p;
 juce::AudioProcessor::BusesLayout layout;
 layout.outputBuses.add(juce::AudioChannelSet::stereo());
 verify(p.setBusesLayout(layout),"stereo instrument layout rejected");
 verify(p.acceptsMidi(),"instrument must accept MIDI");
 verify(p.getNumPrograms()>=10,"factory kits missing");
 for(int sr:{44100,48000,96000}){
  p.prepareToPlay(sr,64);
  for(int program=0;program<p.getNumPrograms();program+=3){
   p.selectProgram(program);
   for(int size:{1,17,64,512,2048})
    for(int note:{36,38,42,46})
     verify(play(p,sr,size,note)>1e-4f,"a drum note produced no audio");
  }
 }
 // notes that are not drums are ignored
 p.prepareToPlay(48000,256);
 p.selectProgram(0);
 verify(play(p,48000,256,60)<1e-6f,"a note outside the drum map must be silent");

 // the audition buttons play through the audio thread
 p.audition(0);
 verify(blockRms(p,1024)>1e-4f,"audition did not play the kick");
 for(int i=0;i<40;++i) blockRms(p,2048);
 verify(p.voicesSounding.load()==0,"a hit must end");

 // MIDI note learn: arm the snare, play a key, and that key plays the snare
 {
  p.prepareToPlay(48000,256);
  p.selectProgram(0);
  p.startLearn(1);
  verify(p.learning()==1,"learn not armed");
  verify(play(p,48000,256,61)<1e-6f,"the learning note must not sound");
  p.flushLearn();
  verify(p.learning()<0,"learn must end with the note");
  verify(std::abs(get(p,"NOTE_SNARE")-61.f)<.01f,"the snare did not take the learned note");
  verify(play(p,48000,256,61)>1e-4f,"the learned note must play the snare");
  param(p,"NOTE_KICK",60.f);
  verify(play(p,48000,256,60)>1e-4f,"a note set by hand must play");
  param(p,"NOTE_KICK",36.f); param(p,"NOTE_SNARE",38.f);
  p.flushLearn();
 }
 // GENERATE: new sounds, the locked voice kept, levels on target, one step back returns the old sound
 {
  p.selectProgram(0);
  const float kickBefore=get(p,"K_TUNE"), snareBefore=get(p,"S_TUNE"), hatBefore=get(p,"H_TUNE");
  param(p,"LOCK_SNARE",1.f);
  p.generate(7);
  verify(std::abs(get(p,"S_TUNE")-snareBefore)<1e-3f,"a locked snare changed");
  verify(std::abs(get(p,"K_TUNE")-kickBefore)>1e-3f || std::abs(get(p,"H_TUNE")-hatBefore)>1e-3f,"GENERATE changed nothing");
  verify(p.canGoBack(),"no step back after GENERATE");
  verify(blockRms(p,2048)>1e-4f,"GENERATE does not play the new sound");
  p.mutate(1);
  p.goBack(); p.goBack();
  verify(std::abs(get(p,"K_TUNE")-kickBefore)<.05f && std::abs(get(p,"H_TUNE")-hatBefore)<.5f,"BACK did not return the original sound");
  verify(p.canGoForward(),"no step forward after BACK");
  p.goForward();
  param(p,"LOCK_SNARE",0.f);
  p.generate(2);
  verify(std::abs(get(p,"S_TUNE")-snareBefore)>1e-3f,"GENERATE SNARE changed nothing");
  p.selectProgram(2);
  verify(!p.canGoBack(),"a new kit starts a new history");
 }
 // EXPORT: four WAV files, not empty
 {
  auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("forge-export-test");
  folder.deleteRecursively();
  const auto made=p.exportSounds(folder);
  verify(made==folder,"export failed");
  for(const char* name:{"Kick.wav","Snare.wav","Hat closed.wav","Hat open.wav"}){
   const auto file=folder.getChildFile(name);
   verify(file.existsAsFile() && file.getSize()>2000,"an exported file is missing or empty");
  }
  folder.deleteRecursively();
 }
 // A host re-sending a (stale) program must not wipe edits; with no edits it applies.
 {
  p.selectProgram(3);
  param(p,"K_DECAY",777.f);
  p.setCurrentProgram(0);
  verify(std::abs(get(p,"K_DECAY")-777.f)<.5f,"a program change from the host wiped the user's settings");
  p.selectProgram(3);
  p.setCurrentProgram(0);
  verify(p.getCurrentProgram()==0,"an unedited kit did not follow the host's program change");
 }
 // state round trip
 p.selectProgram(5);
 param(p,"H_SHAPE",63.f);
 juce::MemoryBlock saved;
 p.getStateInformation(saved);
 InversoForgeProcessor another;
 another.setStateInformation(saved.getData(),static_cast<int>(saved.getSize()));
 verify(std::abs(get(another,"H_SHAPE")-63.f)<.1f,"state restore failed");
 verify(another.getCurrentProgram()==5,"program index not restored");

 // editor
 std::unique_ptr<juce::AudioProcessorEditor> editor(p.createEditor());
 verify(editor!=nullptr && editor->getWidth()>0,"editor failed to open");
 if(const char* path=std::getenv("ABISMO_SNAPSHOT")){
  const auto image=editor->createComponentSnapshot(editor->getLocalBounds());
  juce::File file(juce::File::getCurrentWorkingDirectory().getChildFile(path));
  file.deleteFile();
  juce::FileOutputStream out(file);
  juce::PNGImageFormat().writeImageToStream(image,out);
 }
 editor.reset();
 std::puts("Forge JUCE host smoke passed");
}
