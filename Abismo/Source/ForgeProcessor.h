#pragma once
#include <JuceHeader.h>
#include "AbismoUI.h"
#include "DSP/ForgeEngine.h"
#include "DSP/ForgeGenerator.h"
#include <array>
#include <atomic>
#include <vector>

#ifndef INVERSO_FORGE_PIECE
#define INVERSO_FORGE_PIECE 0
#endif

// FORGE KICK, FORGE SNARE and FORGE HATS: one plugin for each piece, built from the same code (the piece is
// chosen when the plugin is compiled). Each has only its own parameters, its own generator and its own notes.
class InversoForgeProcessor final : public juce::AudioProcessor {
public:
 static constexpr inverso_abismo::forge::Piece piece = static_cast<inverso_abismo::forge::Piece>(INVERSO_FORGE_PIECE);
 static constexpr int voices = piece == inverso_abismo::forge::Piece::Kick ? 1 : piece == inverso_abismo::forge::Piece::Snare ? 2 : 12;   // engine voices (bit mask)
 InversoForgeProcessor();
 ~InversoForgeProcessor() override = default;
 void prepareToPlay(double sampleRate,int samplesPerBlock) override;
 void releaseResources() override;
 void processBlock(juce::AudioBuffer<float>&,juce::MidiBuffer&) override;
 using AudioProcessor::processBlock;
 bool isBusesLayoutSupported(const BusesLayout&) const override;
 juce::AudioProcessorEditor* createEditor() override;
 bool hasEditor() const override {return true;}
 const juce::String getName() const override {return juce::String("INVERSO FORGE ")+inverso_abismo::forge::pieceName(piece);}
 bool acceptsMidi()const override{return true;}
 bool producesMidi()const override{return false;}
 bool isMidiEffect()const override{return false;}
 double getTailLengthSeconds()const override{return 3.0;}
 int getNumPrograms()override;
 int getCurrentProgram()override{return currentProgram;}
 void setCurrentProgram(int)override; // from the host: never over your edits
 void selectProgram(int);            // from the preset bar: always applies
 const juce::String getProgramName(int)override;
 void changeProgramName(int,const juce::String&)override{}
 void getStateInformation(juce::MemoryBlock&) override;
 void setStateInformation(const void*,int) override;

 // ---- the generator (message thread): a new sound for this piece in the style chosen, levelled to the loudness of
 // the factory kits and played once so that you hear it.
 void generate();
 void mutate();
 bool canGoBack() const { return historyAt>0; }
 bool canGoForward() const { return historyAt+1<static_cast<int>(history.size()); }
 void goBack();
 void goForward();
 // MIDI note learn: startLearn(voice) arms a voice (0 kick, 1 snare, 2 closed hat, 3 open hat), the next note played on the
 // keyboard becomes its note; the editor's timer calls flushLearn(), which sets the parameter.
 void startLearn(int voice) { learnVoice.store(voice); }
 int learning() const { return learnVoice.load(); }
 void flushLearn();
 // Plays a voice once (0 kick, 1 snare, 2 closed hat, 3 open hat), as a MIDI note would.
 void audition(int voice) { auditionRequest.fetch_or(1<<voice); }
 // Writes this piece's sounds as 24-bit WAV files (Kick; Snare; Hat closed and Hat open) into the folder, or by default into
 // Documents/INVERSO/FORGE/Exports/<time>; returns that folder (none if it failed).
 juce::File exportSounds(juce::File folder={});

 juce::AudioProcessorValueTreeState apvts;
 abismo_ui::MidiLearn midiLearn{*this};
 std::atomic<float> outputPeak{0.f};
 std::atomic<int> voicesSounding{0};
 static juce::AudioProcessorValueTreeState::ParameterLayout makeParameters();
 // Every global parameter: this plugin's from its own parameters, the others at their defaults.
 inverso_abismo::forge::Values currentValues() const;
 static const inverso_abismo::forge::Layout& layout() { return inverso_abismo::forge::layout(piece); }
private:
 void apply(const inverso_abismo::forge::Values&);   // sets this piece's sound parameters to these values
 void remember();                                    // puts the current sound on the history
 inverso_abismo::forge::Engine engine;
 std::vector<std::atomic<float>*> raw;               // by local index
 std::atomic<int> auditionRequest{0};
 std::atomic<int> learnVoice{-1}, learnedNote{-1};   // learnedNote: note | voice << 8
 std::vector<inverso_abismo::forge::Values> history;
 int historyAt=-1;
 std::uint32_t seedCounter=0;
 int currentProgram=0;
 bool prepared=false;
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InversoForgeProcessor)
};
