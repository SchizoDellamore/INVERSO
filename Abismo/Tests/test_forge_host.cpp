#include "../Source/ForgeProcessor.h"
#include <JuceHeader.h>
#include "StateRoundTrip.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>

using inverso_abismo::forge::Piece;
constexpr Piece piece = InversoForgeProcessor::piece;
constexpr bool isKick = piece == Piece::Kick, isSnare = piece == Piece::Snare;
// what this piece is called in the parameter list
static const char* tuneId = isKick ? "K_TUNE" : isSnare ? "S_TUNE" : "H_TUNE";
static const char* editId = isKick ? "K_DECAY" : isSnare ? "S_NOISE_DECAY" : "H_CLOSED_DECAY";
static const char* shapeId = isKick ? "K_BODY" : isSnare ? "S_BODY" : "H_SHAPE";
static const char* noteId = isKick ? "NOTE_KICK" : isSnare ? "NOTE_SNARE" : "NOTE_CLOSED";
static const int mainNote = isKick ? 36 : isSnare ? 38 : 42;
static const int myVoice = isKick ? 0 : isSnare ? 1 : 2;

static void verify(bool okay,const char* message){
 if(!okay){std::fprintf(stderr,"HOST SMOKE FAILED: %s\n",message);std::exit(1);}
}
static void param(InversoForgeProcessor& p,const char* name,float value){
 auto* raw=dynamic_cast<juce::RangedAudioParameter*>(p.apvts.getParameter(name));
 verify(raw!=nullptr,name);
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
 juce::AudioProcessor::BusesLayout layoutOfBuses;
 layoutOfBuses.outputBuses.add(juce::AudioChannelSet::stereo());
 verify(p.setBusesLayout(layoutOfBuses),"stereo instrument layout rejected");
 verify(p.acceptsMidi(),"instrument must accept MIDI");
 verify(p.getNumPrograms()>=10,"factory kits missing");
 verify(p.getName().endsWith(inverso_abismo::forge::pieceName(piece)),"the plugin must carry its piece's name");
 // only this piece's parameters
 verify(p.apvts.getParameter(tuneId)!=nullptr,"the piece's own parameter is missing");
 verify(p.apvts.getParameter(isKick?"S_TUNE":"K_TUNE")==nullptr,"another piece's parameter must not be here");
 for(int sr:{44100,48000,96000}){
  p.prepareToPlay(sr,64);
  for(int program=0;program<p.getNumPrograms();program+=3){
   p.selectProgram(program);
   for(int size:{1,17,64,512,2048}){
    verify(play(p,sr,size,mainNote)>1e-4f,"the piece's note produced no audio");
    if(piece==Piece::Hats) verify(play(p,sr,size,46)>1e-4f,"the open hat note produced no audio");
   }
  }
 }
 // notes of the other pieces and notes outside the map are silent
 p.prepareToPlay(48000,256);
 p.selectProgram(0);
 verify(play(p,48000,256,60)<1e-6f,"a note outside the drum map must be silent");
 for(int other:{36,38,42,46}){
  const bool mine=(InversoForgeProcessor::voices&(other==36?1:other==38?2:other==42?4:8))!=0;
  if(!mine) verify(play(p,48000,256,other)<1e-6f,"the note of another piece must be silent");
 }

 // the audition buttons play through the audio thread
 p.audition(myVoice);
 verify(blockRms(p,1024)>1e-4f,"audition did not play");
 for(int i=0;i<40;++i) blockRms(p,2048);
 verify(p.voicesSounding.load()==0,"a hit must end");

 // MIDI note learn: arm, play a key, and that key plays the sound
 {
  p.prepareToPlay(48000,256);
  p.selectProgram(0);
  p.startLearn(myVoice);
  verify(p.learning()==myVoice,"learn not armed");
  verify(play(p,48000,256,61)<1e-6f,"the learning note must not sound");
  p.flushLearn();
  verify(p.learning()<0,"learn must end with the note");
  verify(std::abs(get(p,noteId)-61.f)<.01f,"the sound did not take the learned note");
  verify(play(p,48000,256,61)>1e-4f,"the learned note must play the sound");
  param(p,noteId,60.f);
  verify(play(p,48000,256,60)>1e-4f,"a note set by hand must play");
  param(p,noteId,static_cast<float>(mainNote));
  p.flushLearn();
 }
 // GENERATE: a new sound, one step back returns the old one, a new kit starts a new history
 {
  p.selectProgram(0);
  const float before=get(p,tuneId), decayBefore=get(p,editId);
  p.generate();
  verify(std::abs(get(p,tuneId)-before)>1e-3f || std::abs(get(p,editId)-decayBefore)>1e-3f,"GENERATE changed nothing");
  verify(p.canGoBack(),"no step back after GENERATE");
  verify(blockRms(p,2048)>1e-4f,"GENERATE does not play the new sound");
  p.mutate();
  p.goBack(); p.goBack();
  verify(std::abs(get(p,tuneId)-before)<.05f,"BACK did not return the original sound");
  verify(p.canGoForward(),"no step forward after BACK");
  p.goForward();
  p.selectProgram(2);
  verify(!p.canGoBack(),"a new kit starts a new history");
 }
 // EXPORT: the piece's WAV files, not empty
 {
  auto folder=juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("forge-export-test");
  folder.deleteRecursively();
  const auto made=p.exportSounds(folder);
  verify(made==folder,"export failed");
  const char* wanted[2]={isKick?"Kick.wav":isSnare?"Snare.wav":"Hat closed.wav", "Hat open.wav"};
  for(int i=0;i<(piece==Piece::Hats?2:1);++i){
   const auto file=folder.getChildFile(wanted[i]);
   verify(file.existsAsFile() && file.getSize()>2000,"an exported file is missing or empty");
  }
  verify(folder.findChildFiles(juce::File::findFiles,false,"*.wav").size()==(piece==Piece::Hats?2:1),"only this piece's sounds are exported");
  folder.deleteRecursively();
 }
 // A host re-sending a (stale) program must not wipe edits; with no edits it applies.
 {
  p.selectProgram(3);
  param(p,editId,isKick?777.f:isSnare?333.f:77.f);
  const float edited=get(p,editId);
  p.setCurrentProgram(0);
  verify(std::abs(get(p,editId)-edited)<.5f,"a program change from the host wiped the user's settings");
  p.selectProgram(3);
  p.setCurrentProgram(0);
  verify(p.getCurrentProgram()==0,"an unedited kit did not follow the host's program change");
 }
 // state round trip
 p.selectProgram(5);
 param(p,shapeId,63.f);
 juce::MemoryBlock saved;
 p.getStateInformation(saved);
 InversoForgeProcessor another;
 another.setStateInformation(saved.getData(),static_cast<int>(saved.getSize()));
 verify(std::abs(get(another,shapeId)-63.f)<.1f,"state restore failed");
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
