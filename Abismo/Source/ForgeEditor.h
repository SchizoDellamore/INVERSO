#pragma once
#include <JuceHeader.h>
#include "SoftUI.h"
#include "ForgeProcessor.h"
#include "DSP/ForgeRender.h"

class InversoForgeEditor final : public juce::AudioProcessorEditor, private juce::Timer {
public:
 explicit InversoForgeEditor(InversoForgeProcessor&);
 ~InversoForgeEditor() override;
 void resized() override;
 void refresh() { timerCallback(); } // what the timer does, on demand (tests, snapshots)
private:
 void timerCallback() override;
 float value(int param) const;
 void redraw(bool force);
 InversoForgeProcessor& processor;
 soft::Look look;
 soft::Body body;
 soft::PresetBar presets;
 std::vector<std::unique_ptr<soft::Module>> modules;   // the piece, its generator, its MIDI notes
 std::unique_ptr<soft::Master> master;
 juce::TextButton playButton{"PLAY"}, playClosed{"CLOSED"}, playOpen{"OPEN"};
 std::array<juce::TextButton,4> learn;   // LEARN for each voice of the piece
 juce::TextButton generateButton{"GENERATE"}, mutateButton{"MUTATE"}, back{"BACK"}, forward{"FORWARD"}, exportButton{"EXPORT WAV"};
 inverso_abismo::forge::Values shown{};
 std::array<inverso_abismo::forge::Hit,4> pictures;
 bool picturesValid=false;
 juce::String status;
 juce::uint32 statusUntil=0;
 juce::TooltipWindow tooltips{this, 600};
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InversoForgeEditor)
};
