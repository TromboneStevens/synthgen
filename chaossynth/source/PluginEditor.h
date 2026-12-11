#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"

/**
    ChaosSynth editor.

    A compact panel of labelled knobs, a prominent RANDOMIZE button, and a
    CHAOS slider that scales how extreme a randomize is. The knob grid is built
    generically from the parameter tree so adding a parameter needs no GUI code.
*/
class ChaosSynthEditor : public juce::AudioProcessorEditor
{
public:
    explicit ChaosSynthEditor (ChaosSynthProcessor&);
    ~ChaosSynthEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label  label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    void addKnob (const juce::String& paramID, const juce::String& text);

    ChaosSynthProcessor& processor;

    juce::OwnedArray<Knob> knobs;

    juce::TextButton randomizeButton { "RANDOMIZE" };
    juce::Slider     chaosSlider;
    juce::Label      chaosLabel { {}, "CHAOS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chaosAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChaosSynthEditor)
};
