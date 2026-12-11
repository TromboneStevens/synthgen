#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <random>

/**
    The chaos engine.

    Writes fresh values into every DSP parameter of the tree. How far each
    value strays from a tame "sweet spot" is scaled by the chaos amount
    (0 = safe and musical, 1 = unhinged). This is the C++ port of the Python
    randomizer's idea: bounded, perceptually-scaled sampling, with a single
    intensity control.

    A chaos value blends between a narrow "safe" range and the parameter's full
    legal range, so the same call is gentle at 0.2 and wild at 0.9.
*/
class Randomizer
{
public:
    Randomizer();

    /** Randomize all DSP parameters. chaos in [0,1]. Thread: message thread. */
    void randomize (juce::AudioProcessorValueTreeState& apvts, float chaos);

    /** Reseed for reproducibility (optional). */
    void setSeed (unsigned int seed) { rng.seed (seed); }

private:
    // Linear sample blended between a safe sub-range and the full range.
    float ranged (float lo, float hi, float safeLo, float safeHi, float chaos);
    // Log-uniform variant (for frequencies / times).
    float rangedLog (float lo, float hi, float safeLo, float safeHi, float chaos);
    // Weighted coin: probability of "true" rises with chaos.
    bool chaosChance (float baseProb, float chaos);
    int  pickInt (int lo, int hi);

    void setParam (juce::AudioProcessorValueTreeState& apvts,
                   const juce::String& id, float value01OrRaw);

    std::mt19937 rng;
    std::uniform_real_distribution<float> uni { 0.0f, 1.0f };
};
