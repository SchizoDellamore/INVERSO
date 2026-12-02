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
 std::vector<std::unique_ptr<soft::Module>> modules;
 std::unique_ptr<soft::Master> master;
 juce::TextButton playKick{"PLAY"}, playSnare{"PLAY"}, playClosed{"CLOSED"}, playOpen{"OPEN"};
 juce::TextButton learnKick{"KICK"}, learnSnare{"SNARE"}, learnClosed{"CLOSED"}, learnOpen{"OPEN"};
 juce::TextButton generateAll{"GENERATE ALL"}, generateKick{"KICK"}, generateSnare{"SNARE"}, generateHat{"HATS"};
 juce::TextButton mutateAll{"MUTATE ALL"}, back{"BACK"}, forward{"FORWARD"}, exportButton{"EXPORT WAV"};
 inverso_abismo::forge::Values shown{};
 std::array<inverso_abismo::forge::Hit,4> pictures;
 bool picturesValid=false;
 juce::String status;
 juce::uint32 statusUntil=0;
 juce::TooltipWindow tooltips{this, 600};
 JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(InversoForgeEditor)
};
