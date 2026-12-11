#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "SynthVoice.h"
#include "Randomizer.h"
#include "Kit.h"

/**
    ChaosSynth processor.

    A small polyphonic subtractive/phase synth whose whole reason for existing
    is the Randomize button: one click rewrites every parameter, scaled by the
    chaos slider, so you can audition fresh patches instantly inside the DAW.
*/
class ChaosSynthProcessor : public juce::AudioProcessor
{
public:
    ChaosSynthProcessor();
    ~ChaosSynthProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "ChaosSynth"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int sizeInBytes) override;

    // Exposed to the editor.
    juce::AudioProcessorValueTreeState apvts;

    // Re-roll the currently selected category.
    void randomizeNow();
    // Select a category and immediately roll a patch of that type.
    void randomizeAs (Randomizer::Category category);
    Randomizer::Category getCategory() const { return currentCategory; }

    // Kit mode: one instance acts as a kick/snare/hat drum kit, all sharing a
    // rolled "vibe". Randomizing while on rolls a fresh coherent kit.
    void setKitMode (bool on);
    bool isKitMode() const { return kitMode; }

    // Global genre bias applied to every roll.
    void setGenre (int g);
    int  getGenre() const;

    // Trigger a drum piece from the GUI pads (injects a MIDI note).
    void triggerPiece (int piece);

    // Per-piece lock: a locked piece keeps its sound when the kit is rerolled.
    void setPieceLocked (int piece, bool locked);
    bool isPieceLocked (int piece) const;

private:
    ChaosVoice::Params gatherParams();         // read tree -> plain struct

    juce::Synthesiser synth;
    static constexpr int kNumVoices = 8;

    Randomizer randomizer;
    Randomizer::Category currentCategory { Randomizer::Category::Random };

    // Kit mode state. kitPieces holds one param set per drum piece, rolled to
    // share a vibe. Voices read it when kitMode is on. lockedPieces keeps a
    // loved piece's sound through a reroll.
    bool kitMode = false;
    ChaosVoice::Params kitPieces[chaos::kit::NumPieces];
    bool lockedPieces[chaos::kit::NumPieces] = { false };

    // Set by randomize (message thread), consumed in processBlock (audio
    // thread) to hard-cut sounding voices so patches never overlap.
    std::atomic<bool> panicRequested { false };

    // GUI pad hits are collected here and merged into the MIDI stream so a
    // click plays a note on the audio thread safely.
    juce::MidiMessageCollector midiCollector;

    // Mono mode: the note currently held, so a new note-on can release it.
    int monoHeldNote = -1;

    // Processor-level effects, chained: chorus -> phaser -> delay -> reverb.
    juce::dsp::Chorus<float> chorus;
    juce::dsp::Phaser<float> phaser;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear>
        delayLine { 192000 }; // up to ~2 s at 96 kHz
    float delayFeedbackState[2] = { 0.0f, 0.0f };
    juce::dsp::Reverb reverb;
    juce::dsp::Reverb::Parameters reverbParams;

    // Always-on safety brickwall limiter: catches only ear-hurting peaks, does
    // nothing to normal-level sound (no dynamics flattening).
    juce::dsp::Limiter<float> limiter;

    double currentSampleRate = 44100.0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChaosSynthProcessor)
};
