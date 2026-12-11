#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <random>
#include "SynthVoice.h"
#include "Kit.h"
#include "Genre.h"

/**
    The chaos engine.

    Writes fresh values into every DSP parameter of the tree. How far each
    value strays from a tame "sweet spot" is scaled by the chaos amount
    (0 = safe and musical, 1 = unhinged).

    Randomization is category-aware: Bass, Lead, Pluck, and Drum each constrain
    the same parameters to a different musical range (low mono bass, bright
    cutting leads, short plucks, punchy percussion), while Random lets anything
    happen. This mirrors the category "profiles" from the earlier Python tool.
*/
class Randomizer
{
public:
    enum class Category { Random, Bass, Lead, Pluck, Drum };

    Randomizer();

    /** Randomize all DSP parameters for a category. chaos in [0,1]. */
    void randomize (juce::AudioProcessorValueTreeState& apvts,
                    Category category, float chaos);

    void setSeed (unsigned int seed) { rng.seed (seed); }

    /** Set the active genre; biases every subsequent roll toward that style. */
    void setGenre (int g) { genre = chaos::genre::profile (g); genreId = g; }
    int  getGenre() const { return genreId; }

    static const char* categoryName (Category c);

    /** Roll a coherent drum kit: fills each piece with a param set that shares
        one "vibe" (same space/drive/tightness/pitch centre) so they mesh as a
        set. Pieces whose locked[] flag is true are left untouched, so a loved
        piece survives a reroll. Also writes the shared reverb into the tree. */
    void randomizeKit (juce::AudioProcessorValueTreeState& apvts,
                       ChaosVoice::Params* pieces /* [NumPieces] */,
                       const bool* locked /* [NumPieces] or null */, float chaos);

private:
    // --- sampling helpers -------------------------------------------------
    float ranged (float lo, float hi, float safeLo, float safeHi, float chaos);
    float rangedLog (float lo, float hi, float safeLo, float safeHi, float chaos);
    bool  chaosChance (float baseProb, float chaos);
    int   pickInt (int lo, int hi);
    int   pickWeighted (std::initializer_list<int> values,
                        std::initializer_list<float> weights);
    void  setParam (juce::AudioProcessorValueTreeState& apvts,
                    const juce::String& id, float raw);

    // Roll the shared tail effects (chorus/phaser/delay/reverb) with per-
    // category base probabilities.
    void  randomizeFx (juce::AudioProcessorValueTreeState& apvts, float chaos,
                       float chorusP, float phaserP, float delayP, float reverbP);

    // Roll LFO2 and the mod-matrix slots. movement 0..1 scales how much
    // modulation gets wired up (and chaos widens the ranges).
    void  randomizeMod (juce::AudioProcessorValueTreeState& apvts, float chaos,
                        float movement);

    // --- per-category patch builders -------------------------------------
    void randomizeRandom (juce::AudioProcessorValueTreeState&, float chaos);
    void randomizeBass   (juce::AudioProcessorValueTreeState&, float chaos);
    void randomizeLead   (juce::AudioProcessorValueTreeState&, float chaos);
    void randomizePluck  (juce::AudioProcessorValueTreeState&, float chaos);
    void randomizeDrum   (juce::AudioProcessorValueTreeState&, float chaos);

    std::mt19937 rng;
    std::uniform_real_distribution<float> uni { 0.0f, 1.0f };

    // Post-pass: nudge already-rolled global tone (drive, cutoff, detune)
    // toward the active genre.
    void applyGenreGlobals (juce::AudioProcessorValueTreeState& apvts, float chaos);

    // Post-pass: estimate the rolled patch's loudness from its params and set
    // master gain so patches land in a consistent range (if Normalize is on).
    void applyLoudnessNormalize (juce::AudioProcessorValueTreeState& apvts);

    int genreId = chaos::genre::None;
    chaos::genre::Profile genre = chaos::genre::profile (chaos::genre::None);
};
