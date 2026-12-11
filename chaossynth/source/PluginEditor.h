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
        bool         isMain = false;  // shown on the Main (performance) tab
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };

    // isMain = include this knob on the clean Main tab (the high-value ones).
    void addKnob (const juce::String& paramID, const juce::String& text, bool isMain = false);

    // Tab switching: Main = performance view, Advanced = every control.
    bool showAdvanced = false;
    juce::TextButton mainTabButton { "MAIN" };
    juce::TextButton advTabButton  { "ADVANCED" };
    void setTab (bool advanced);
    void applyTabVisibility();

    ChaosSynthProcessor& processor;

    juce::OwnedArray<Knob> knobs;

    juce::TextButton randomizeButton { "RANDOMIZE" };
    juce::Slider     chaosSlider;
    juce::Label      chaosLabel { {}, "CHAOS" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> chaosAttach;

    // Per-effect on/off toggles. Independent of the randomizer: flip one off to
    // hear the dry synth, back on to restore exactly the rolled amount.
    struct FxToggle
    {
        juce::ToggleButton button;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attach;
    };
    void addFxToggle (const juce::String& paramID, const juce::String& text);
    juce::OwnedArray<FxToggle> fxToggles;
    juce::Label fxLabel { {}, "FX" };

    // Category buttons: each selects a sound type and rolls a patch of it.
    void addCategoryButton (Randomizer::Category category, const juce::String& text);
    void refreshCategoryHighlight();
    struct CatButton
    {
        juce::TextButton button;
        Randomizer::Category category;
    };
    juce::OwnedArray<CatButton> categoryButtons;
    juce::Label categoryLabel { {}, "DICE:" };

    // Kit mode toggle + MPC-style pads.
    juce::TextButton kitButton { "KIT MODE" };
    juce::ComboBox   genreBox;
    juce::Label      genreLabel { {}, "GENRE" };
    void addPad (int piece, const juce::String& text);
    void refreshKitUI();
    struct Pad
    {
        juce::TextButton button;   // plays the piece
        juce::TextButton lock;     // locks the piece through rerolls
        int piece = 0;
    };
    juce::OwnedArray<Pad> pads;
    juce::Label padsLabel { {}, "PADS" };

    // Modulation matrix rows: [source combo][dest combo][depth knob].
    struct ModRow
    {
        juce::ComboBox src, dst;
        juce::Slider   depth;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> srcAtt, dstAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>   depthAtt;
    };
    juce::OwnedArray<ModRow> modRows;
    juce::Label modLabel { {}, "MOD MATRIX" };
    void addModRow (int slot);

    // LFO tempo-sync controls: a toggle + division combo per LFO.
    struct SyncCtl
    {
        juce::ToggleButton sync;
        juce::ComboBox     division;
        juce::Label        name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>   syncAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> divAtt;
    };
    SyncCtl lfo1Sync, lfo2SyncCtl;
    juce::Label syncLabel { {}, "LFO SYNC" };
    void setupSyncCtl (SyncCtl& c, const juce::String& label,
                       const char* syncId, const char* divId);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChaosSynthEditor)
};
