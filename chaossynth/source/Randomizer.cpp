#include "Randomizer.h"
#include "Parameters.h"

Randomizer::Randomizer()
{
    std::random_device rd;
    rng.seed (rd());
}

float Randomizer::ranged (float lo, float hi, float safeLo, float safeHi, float chaos)
{
    // Blend the sampling window from [safeLo,safeHi] (chaos=0) to [lo,hi] (chaos=1).
    const float a = juce::jmap (chaos, safeLo, lo);
    const float b = juce::jmap (chaos, safeHi, hi);
    return juce::jmap (uni (rng), juce::jmin (a, b), juce::jmax (a, b));
}

float Randomizer::rangedLog (float lo, float hi, float safeLo, float safeHi, float chaos)
{
    const float a = juce::jmap (chaos, safeLo, lo);
    const float b = juce::jmap (chaos, safeHi, hi);
    const float logLo = std::log (juce::jmax (1.0e-4f, juce::jmin (a, b)));
    const float logHi = std::log (juce::jmax (1.0e-4f, juce::jmax (a, b)));
    return std::exp (juce::jmap (uni (rng), logLo, logHi));
}

bool Randomizer::chaosChance (float baseProb, float chaos)
{
    // At chaos 0 the event is rare-ish; at chaos 1 it is near certain.
    const float p = juce::jlimit (0.0f, 1.0f, baseProb + chaos * (1.0f - baseProb));
    return uni (rng) < p;
}

int Randomizer::pickInt (int lo, int hi)
{
    std::uniform_int_distribution<int> d (lo, hi);
    return d (rng);
}

void Randomizer::setParam (juce::AudioProcessorValueTreeState& apvts,
                           const juce::String& id, float raw)
{
    if (auto* p = apvts.getParameter (id))
    {
        // Convert a raw (real-world) value into the normalised 0..1 the host wants.
        const float norm = apvts.getParameterRange (id).convertTo0to1 (raw);
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
    }
}

void Randomizer::randomize (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;
    chaos = juce::jlimit (0.0f, 1.0f, chaos);

    // --- Oscillators ------------------------------------------------------
    setParam (apvts, osc1Wave, (float) pickInt (0, 3));
    setParam (apvts, osc1Level, ranged (0.0f, 1.0f, 0.4f, 0.8f, chaos));
    // Semitone: safe = in tune (0); chaotic = wild octave/interval jumps.
    setParam (apvts, osc1Semi, std::round (ranged (-24.0f, 24.0f, 0.0f, 0.0f, chaos)));

    setParam (apvts, osc2Wave, (float) pickInt (0, 3));
    setParam (apvts, osc2Level, ranged (0.0f, 1.0f, 0.2f, 0.6f, chaos));
    setParam (apvts, osc2Semi, std::round (ranged (-24.0f, 24.0f, -12.0f, 0.0f, chaos)));
    // Detune: safe = subtle width; chaotic = seasick.
    setParam (apvts, osc2Detune, ranged (-50.0f, 50.0f, -8.0f, 8.0f, chaos));

    // --- Filter -----------------------------------------------------------
    setParam (apvts, filterType, (float) pickInt (0, 2));
    setParam (apvts, filterCutoff, rangedLog (60.0f, 16000.0f, 400.0f, 4000.0f, chaos));
    // Resonance: safe stays below self-oscillation; chaos lets it scream.
    setParam (apvts, filterRes, ranged (0.0f, 1.0f, 0.1f, 0.5f, chaos));
    setParam (apvts, filterEnvAmt, ranged (-1.0f, 1.0f, 0.1f, 0.6f, chaos));

    // --- Amp envelope -----------------------------------------------------
    setParam (apvts, ampAttack, rangedLog (0.001f, 3.0f, 0.002f, 0.1f, chaos));
    setParam (apvts, ampDecay, rangedLog (0.02f, 4.0f, 0.1f, 0.8f, chaos));
    setParam (apvts, ampSustain, ranged (0.0f, 1.0f, 0.4f, 0.9f, chaos));
    setParam (apvts, ampRelease, rangedLog (0.01f, 4.0f, 0.1f, 0.6f, chaos));

    // --- Filter envelope --------------------------------------------------
    setParam (apvts, fenvAttack, rangedLog (0.001f, 3.0f, 0.002f, 0.1f, chaos));
    setParam (apvts, fenvDecay, rangedLog (0.02f, 4.0f, 0.1f, 0.8f, chaos));
    setParam (apvts, fenvSustain, ranged (0.0f, 1.0f, 0.2f, 0.7f, chaos));
    setParam (apvts, fenvRelease, rangedLog (0.01f, 4.0f, 0.1f, 0.6f, chaos));

    // --- LFO --------------------------------------------------------------
    setParam (apvts, lfoRate, rangedLog (0.05f, 30.0f, 0.5f, 6.0f, chaos));
    // Mod depths: off-ish when tame, deep and weird when chaotic.
    setParam (apvts, lfoToCutoff, ranged (0.0f, 1.0f, 0.0f, 0.3f, chaos));
    setParam (apvts, lfoToPitch, ranged (0.0f, 1.0f, 0.0f, 0.15f, chaos));

    // --- Effects ----------------------------------------------------------
    // Toggle and amount are set independently: the dice decides whether each
    // effect is engaged (chance rises with chaos), and always writes a usable
    // amount. So flicking an effect on after a roll gives something audible,
    // and flicking it off then on restores exactly the rolled amount.
    setParam (apvts, driveOn, chaosChance (0.3f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, driveAmt, ranged (0.0f, 1.0f, 0.15f, 0.5f, chaos));

    setParam (apvts, reverbOn, chaosChance (0.4f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, reverbMix, ranged (0.0f, 1.0f, 0.2f, 0.5f, chaos));

    // Master gain is left alone so a wild patch cannot blow out levels.
}
