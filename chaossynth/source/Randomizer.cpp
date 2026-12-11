#include "Randomizer.h"
#include "Parameters.h"

Randomizer::Randomizer()
{
    std::random_device rd;
    rng.seed (rd());
}

const char* Randomizer::categoryName (Category c)
{
    switch (c)
    {
        case Category::Bass:  return "Bass";
        case Category::Lead:  return "Lead";
        case Category::Pluck: return "Pluck";
        case Category::Drum:  return "Drum";
        default:              return "Random";
    }
}

// ---------------------------------------------------------------------------
// Sampling helpers
// ---------------------------------------------------------------------------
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
    const float p = juce::jlimit (0.0f, 1.0f, baseProb + chaos * (1.0f - baseProb));
    return uni (rng) < p;
}

int Randomizer::pickInt (int lo, int hi)
{
    std::uniform_int_distribution<int> d (lo, hi);
    return d (rng);
}

int Randomizer::pickWeighted (std::initializer_list<int> values,
                              std::initializer_list<float> weights)
{
    std::discrete_distribution<int> d (weights.begin(), weights.end());
    const int idx = d (rng);
    return *(values.begin() + idx);
}

void Randomizer::setParam (juce::AudioProcessorValueTreeState& apvts,
                           const juce::String& id, float raw)
{
    if (auto* p = apvts.getParameter (id))
    {
        const float norm = apvts.getParameterRange (id).convertTo0to1 (raw);
        p->setValueNotifyingHost (juce::jlimit (0.0f, 1.0f, norm));
    }
}

void Randomizer::randomizeFx (juce::AudioProcessorValueTreeState& apvts, float chaos,
                              float chorusP, float phaserP, float delayP, float reverbP)
{
    using namespace chaos::params;
    // Genre biases reverb presence/amount.
    reverbP *= genre.reverbBias;
    setParam (apvts, chorusOn, chaosChance (chorusP, chaos) ? 1.0f : 0.0f);
    setParam (apvts, chorusMix, ranged (0.0f, 1.0f, 0.2f, 0.5f, chaos));
    setParam (apvts, phaserOn, chaosChance (phaserP, chaos) ? 1.0f : 0.0f);
    setParam (apvts, phaserMix, ranged (0.0f, 1.0f, 0.2f, 0.5f, chaos));
    setParam (apvts, delayOn, chaosChance (delayP, chaos) ? 1.0f : 0.0f);
    setParam (apvts, delayMix, ranged (0.0f, 0.6f, 0.15f, 0.35f, chaos));
    setParam (apvts, delayTime, rangedLog (0.05f, 1.0f, 0.15f, 0.5f, chaos));
    setParam (apvts, delayFeedback, ranged (0.0f, 0.8f, 0.2f, 0.45f, chaos));
    setParam (apvts, reverbOn, chaosChance (juce::jlimit (0.0f, 1.0f, reverbP), chaos) ? 1.0f : 0.0f);
    setParam (apvts, reverbMix, juce::jlimit (0.0f, 1.0f,
                     ranged (0.0f, 1.0f, 0.2f, 0.5f, chaos) * genre.reverbBias));
}

void Randomizer::randomizeMod (juce::AudioProcessorValueTreeState& apvts, float chaos,
                               float movement)
{
    using namespace chaos::params;

    movement = juce::jlimit (0.0f, 1.0f, movement * genre.movementBias);
    const float syncBoost = genre.preferSyncedLfo ? 0.4f : 0.0f;

    // LFO 1: often tempo-synced to a musical division when there's movement,
    // so rhythmic wobbles lock to the beat. Free-run otherwise.
    const bool lfo1Sync = chaosChance (0.5f * movement + syncBoost, chaos * 0.5f + 0.3f);
    setParam (apvts, lfoSync, lfo1Sync ? 1.0f : 0.0f);
    setParam (apvts, lfoDivision, (float) pickWeighted ({1, 2, 3, 4}, {2, 3, 3, 2})); // 1/2..1/16

    // LFO 2.
    setParam (apvts, lfo2Rate, rangedLog (0.05f, 30.0f, 1.0f, 8.0f, chaos));
    setParam (apvts, lfo2ToCutoff, chaosChance (0.3f * movement + 0.1f, chaos)
                                       ? ranged (0.0f, 1.0f, 0.0f, 0.3f, chaos) : 0.0f);
    setParam (apvts, lfo2ToPitch, 0.0f);
    const bool lfo2Sync_ = chaosChance (0.4f * movement, chaos * 0.5f + 0.3f);
    setParam (apvts, lfo2Sync, lfo2Sync_ ? 1.0f : 0.0f);
    setParam (apvts, lfo2Division, (float) pickWeighted ({1, 2, 3, 4}, {2, 3, 3, 2}));

    // Mod matrix: wire up each slot with a probability driven by movement.
    for (int i = 1; i <= kNumModSlots; ++i)
    {
        const juce::String s = juce::String::formatted (modSrcFmt, i);
        const juce::String d = juce::String::formatted (modDstFmt, i);
        const juce::String dep = juce::String::formatted (modDepthFmt, i);

        if (chaosChance (0.25f * movement, chaos * 0.6f + 0.2f))
        {
            setParam (apvts, s, (float) pickInt (0, 4));   // any source
            // Favour musical destinations (cutoff/pitch/pan) over extremes.
            setParam (apvts, d, (float) pickWeighted ({1, 2, 3, 4, 5, 6},
                                                      {4, 2, 2, 2, 3, 1}));
            setParam (apvts, dep, ranged (-1.0f, 1.0f, -0.4f, 0.4f, chaos));
        }
        else
        {
            setParam (apvts, d, 0.0f); // Off
            setParam (apvts, dep, 0.0f);
        }
    }
}

void Randomizer::applyGenreGlobals (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;
    if (genreId == chaos::genre::None)
        return;

    auto read = [&] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    // Darker/brighter filter per genre (Lo-Fi much darker; Hardstyle a bit).
    if (genre.cutoffScale != 1.0f)
        setParam (apvts, filterCutoff, read (filterCutoff) * genre.cutoffScale);

    // Extra drive and a higher chance it's engaged.
    if (genre.driveBias > 0.0f || genre.driveProb > 0.0f)
    {
        const bool driveOnNow = read (driveOn) >= 0.5f;
        if (! driveOnNow && chaosChance (genre.driveProb, chaos))
            setParam (apvts, driveOn, 1.0f);
        if (read (driveOn) >= 0.5f)
            setParam (apvts, driveAmt, read (driveAmt) + genre.driveBias);
    }

    // Extra unison detune (Lo-Fi wobble / warmth).
    if (genre.detuneBias > 0.0f)
        setParam (apvts, unisonDetune, read (unisonDetune) + genre.detuneBias);
}

void Randomizer::applyLoudnessNormalize (juce::AudioProcessorValueTreeState& apvts)
{
    using namespace chaos::params;
    if (apvts.getRawParameterValue (normalize)->load() < 0.5f)
        return;

    auto read = [&] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    // Rough loudness estimate from the params that drive output level. This is
    // a parameter-space approximation (not measured audio): enough to pull in
    // the outliers so no roll is ear-splitting or near-silent.
    float est = read (osc1Level) + read (osc2Level) + read (noiseLevel);
    // Unison stacks energy; drive and resonance add perceived loudness.
    est *= 1.0f + 0.12f * (read (unisonVoices) - 1.0f);
    est += read (driveAmt) * (read (driveOn) >= 0.5f ? 0.6f : 0.0f);
    est += read (filterRes) * 0.3f;
    est = juce::jmax (0.05f, est); // floor so silent-ish patches still get lifted

    // Target a consistent output energy; solve for the master gain that lands
    // there, then clamp so we only ever correct outliers (0.3x..1.0x), never
    // pump a tiny patch to full blast or kill a loud one entirely.
    const float target = 0.9f;
    float gain = juce::jlimit (0.3f, 1.0f, target / est);
    setParam (apvts, masterGain, gain);
}

// ---------------------------------------------------------------------------
// Dispatch
// ---------------------------------------------------------------------------
void Randomizer::randomize (juce::AudioProcessorValueTreeState& apvts,
                            Category category, float chaos)
{
    chaos = juce::jlimit (0.0f, 1.0f, chaos);
    switch (category)
    {
        case Category::Bass:  randomizeBass (apvts, chaos);  break;
        case Category::Lead:  randomizeLead (apvts, chaos);  break;
        case Category::Pluck: randomizePluck (apvts, chaos); break;
        case Category::Drum:  randomizeDrum (apvts, chaos);  break;
        default:              randomizeRandom (apvts, chaos); break;
    }
    applyLoudnessNormalize (apvts);
}

// ---------------------------------------------------------------------------
// Kit  --  roll a coherent kick/snare/hat set sharing one vibe.
//
// The trick to "meshing": roll a shared character ONCE (space, drive, tightness,
// pitch centre), then build each piece from its own role (kick=low thump,
// snare/hat=noise) while inheriting that shared character.
// ---------------------------------------------------------------------------
void Randomizer::randomizeKit (juce::AudioProcessorValueTreeState& apvts,
                               ChaosVoice::Params* pieces, const bool* locked, float chaos)
{
    using namespace chaos::kit;

    auto isLocked = [locked] (int p) { return locked != nullptr && locked[p]; };

    // --- Shared "vibe" rolled once, applied to every piece ----------------
    const bool  vibeReverbOn = chaosChance (0.5f, chaos);
    const float vibeReverb   = vibeReverbOn ? ranged (0.0f, 0.7f, 0.1f, 0.35f, chaos) : 0.0f;
    const float vibeDrive    = chaosChance (0.5f, chaos)
                                 ? ranged (0.0f, 0.9f, 0.15f, 0.5f, chaos) : 0.0f;
    // Tightness 0..1: 0 = loose/boomy (longer decays), 1 = tight/snappy.
    const float tightness    = ranged (0.0f, 1.0f, 0.4f, 0.8f, chaos);
    // Pitch centre: a GENTLE shared tuning shift so the kit feels "tuned"
    // together without pushing a kick out of the bass region. Kept small.
    const float pitchCentre  = std::round (ranged (-5.0f, 5.0f, -2.0f, 2.0f, chaos));
    const float decayScale   = juce::jmap (tightness, 1.6f, 0.5f); // loose->long, tight->short

    auto applyVibe = [&] (ChaosVoice::Params& p)
    {
        p.drive = vibeDrive;
        p.ampD *= decayScale;
        p.ampR *= decayScale;
        p.osc1Semi += pitchCentre;
        p.osc2Semi += pitchCentre;
    };

    // --- Kick: deep THUMP. A low sine body (~45-60 Hz), a punchy click, and a
    //     fast, dramatic downward pitch drop. Kept tight so it thumps instead
    //     of ringing like a bass note.
    if (! isLocked (Kick))
    {
        ChaosVoice::Params k;
        // Reference 110 Hz (A2). -14..-11 semis -> ~49-58 Hz fundamental.
        k.osc1Wave = pickWeighted ({0, 3}, {5, 1}); // mostly pure sine for weight
        k.osc1Level = ranged (0.75f, 1.0f, 0.9f, 1.0f, chaos);
        k.osc1Semi = ranged (-15.0f, -10.0f, -14.0f, -11.0f, chaos);
        k.osc2Wave = 0; k.osc2Level = ranged (0.0f, 0.3f, 0.0f, 0.1f, chaos);
        k.osc2Semi = -12.0f; k.osc2Detune = 0.0f;
        // A real click transient (beater attack) so the kick cuts through.
        k.noiseLevel = ranged (0.05f, 0.4f, 0.1f, 0.25f, chaos);
        // The "oomph": a big, fast pitch drop. Starts ~2-4 octaves up and
        // slams down in 25-70 ms. This downward sweep IS the thump.
        k.pitchEnvAmt = juce::jlimit (0.0f, 48.0f,
                            ranged (24.0f, 48.0f, 30.0f, 42.0f, chaos) * genre.kickPitchDropScale);
        // Hardstyle reverse-bass: a longer pitch drop that becomes a distorted
        // tonal tail instead of an instant thump.
        k.pitchEnvDecay = genre.kickReverseTail
                            ? rangedLog (0.08f, 0.35f, 0.12f, 0.25f, chaos)
                            : rangedLog (0.015f, 0.09f, 0.025f, 0.06f, chaos);
        // Keep it low-end focused: cutoff stays low so it's weight, not buzz.
        k.filterType = 0;
        k.cutoff = rangedLog (120.0f, 900.0f, 200.0f, 500.0f, chaos);
        k.res = ranged (0.0f, 0.3f, 0.05f, 0.15f, chaos);
        k.filterEnvAmt = ranged (0.0f, 0.5f, 0.1f, 0.3f, chaos);
        // Tight by default: short decay so it thumps and gets out of the way.
        // Genre scales this: Hardstyle long (booming distorted tail), House
        // short/punchy, Lo-Fi a touch longer/softer.
        k.ampA = 0.0008f;
        k.ampD = juce::jlimit (0.05f, 1.5f,
                     ranged (0.08f, 0.5f, 0.12f, 0.28f, chaos) * genre.kickDecayScale);
        k.ampS = 0.0f;
        k.ampR = ranged (0.03f, 0.15f, 0.05f, 0.1f, chaos);
        k.fA = 0.001f; k.fD = 0.06f; k.fS = 0.0f; k.fR = 0.06f;
        // Kick sets its own decay (we just tuned it); don't let the shared
        // tightness scaling stretch it back into a ringing tone.
        const float savedD = k.ampD, savedR = k.ampR;
        applyVibe (k);
        k.ampD = savedD; k.ampR = savedR;
        // A touch of drive for weight, plus the genre's kick drive (Hardstyle
        // kicks are heavily distorted).
        k.drive = juce::jlimit (0.0f, 1.0f,
                      juce::jmax (k.drive, ranged (0.0f, 0.4f, 0.1f, 0.25f, chaos))
                      + genre.kickDriveBias);
        pieces[Kick] = k;
    }

    // --- Snare: noise + a bit of tone, mid, medium-short ------------------
    if (! isLocked (Snare))
    {
        ChaosVoice::Params s;
        s.osc1Wave = pickInt (0, 3);
        s.osc1Level = ranged (0.0f, 0.4f, 0.1f, 0.25f, chaos);
        // ~165-220 Hz tonal body (reference 110 Hz + 8..14 semis).
        s.osc1Semi = ranged (6.0f, 16.0f, 8.0f, 14.0f, chaos);
        s.osc2Level = 0.0f; s.osc2Semi = 0.0f; s.osc2Detune = 0.0f;
        s.noiseLevel = ranged (0.4f, 1.0f, 0.6f, 0.85f, chaos); // the body
        s.pitchEnvAmt = 0.0f; s.pitchEnvDecay = 0.05f;
        s.filterType = pickWeighted ({1, 0}, {2, 1}); // band/low
        s.cutoff = rangedLog (600.0f, 6000.0f, 1500.0f, 4000.0f, chaos);
        s.res = ranged (0.0f, 0.6f, 0.15f, 0.4f, chaos);
        s.filterEnvAmt = ranged (-0.3f, 0.6f, 0.0f, 0.3f, chaos);
        s.ampA = 0.0005f; s.ampD = 0.18f; s.ampS = 0.0f; s.ampR = 0.1f;
        s.fA = 0.0005f; s.fD = 0.1f; s.fS = 0.0f; s.fR = 0.08f;
        applyVibe (s);
        pieces[Snare] = s;
    }

    // --- Hats: bright high-passed noise. Closed = very short, Open = long
    //     ringing tail. They share a tone (same cutoff family) so they sound
    //     like one hi-hat; the closed hat chokes the open one when played.
    {
        const float hatCutoff = rangedLog (3000.0f, 14000.0f, 6000.0f, 11000.0f, chaos);
        const float hatRes    = ranged (0.0f, 0.5f, 0.1f, 0.3f, chaos);

        auto buildHat = [&] (bool open)
        {
            ChaosVoice::Params h;
            h.osc1Level = 0.0f; h.osc2Level = 0.0f;
            h.osc1Semi = 0.0f; h.osc2Semi = 0.0f; h.osc2Detune = 0.0f;
            h.noiseLevel = ranged (0.5f, 1.0f, 0.7f, 0.95f, chaos);
            h.pitchEnvAmt = 0.0f; h.pitchEnvDecay = 0.05f;
            h.filterType = 2; // high-pass
            h.cutoff = hatCutoff;
            h.res = hatRes;
            h.filterEnvAmt = 0.0f;
            h.ampA = 0.0003f; h.ampS = 0.0f;
            if (open)
            {
                // Open hat: longer ringing decay.
                h.ampD = ranged (0.15f, 0.8f, 0.25f, 0.55f, chaos);
                h.ampR = ranged (0.1f, 0.5f, 0.15f, 0.35f, chaos);
            }
            else
            {
                // Closed hat: tight tick.
                h.ampD = ranged (0.02f, 0.12f, 0.03f, 0.08f, chaos);
                h.ampR = ranged (0.01f, 0.08f, 0.02f, 0.05f, chaos);
            }
            h.fA = 0.0003f; h.fD = 0.04f; h.fS = 0.0f; h.fR = 0.03f;
            // Keep hats bright/short: only drive from the shared vibe, no pitch
            // shift (applyVibe would move osc semis but hats have no osc).
            h.drive = vibeDrive;
            return h;
        };

        if (! isLocked (ClosedHat)) pieces[ClosedHat] = buildHat (false);
        if (! isLocked (OpenHat))   pieces[OpenHat]   = buildHat (true);
    }

    // --- Clap: a burst of band-passed noise with a fast decay. Real claps are
    //     several quick noise hits; we approximate with a bright noise burst
    //     and a snappy envelope, which reads convincingly as a clap/snap.
    if (! isLocked (Clap))
    {
        ChaosVoice::Params c;
        c.osc1Level = 0.0f; c.osc2Level = 0.0f;
        c.osc1Semi = 0.0f; c.osc2Semi = 0.0f; c.osc2Detune = 0.0f;
        c.noiseLevel = ranged (0.6f, 1.0f, 0.8f, 1.0f, chaos);
        c.pitchEnvAmt = 0.0f; c.pitchEnvDecay = 0.05f;
        c.filterType = 1; // band-pass -> the characteristic clap "crack"
        c.cutoff = rangedLog (1200.0f, 5000.0f, 1800.0f, 3500.0f, chaos);
        c.res = ranged (0.2f, 0.7f, 0.3f, 0.5f, chaos);
        c.filterEnvAmt = 0.0f;
        c.ampA = 0.0005f;
        c.ampD = ranged (0.08f, 0.3f, 0.1f, 0.2f, chaos);
        c.ampS = 0.0f;
        c.ampR = ranged (0.03f, 0.15f, 0.05f, 0.1f, chaos);
        c.fA = 0.0005f; c.fD = 0.08f; c.fS = 0.0f; c.fR = 0.06f;
        c.drive = vibeDrive;
        pieces[Clap] = c;
    }

    // --- Ear candy: a random texture/FX sound each roll -- drip, crackle,
    //     riser, or zap. Adds the little ornamental sounds that give a beat
    //     character and life.
    if (! isLocked (Candy))
    {
        ChaosVoice::Params e;
        e.osc2Level = 0.0f; e.osc2Semi = 0.0f; e.osc2Detune = 0.0f;
        e.ampS = 0.0f;
        const int kind = pickInt (0, 3);
        switch (kind)
        {
            case 0: // Drip: a quick upward pitch blip through a resonant filter.
                e.osc1Wave = 0; e.osc1Level = 0.8f;
                e.osc1Semi = ranged (0.0f, 24.0f, 7.0f, 16.0f, chaos);
                e.noiseLevel = 0.0f; e.noiseType = 0;
                e.pitchEnvAmt = ranged (12.0f, 36.0f, 18.0f, 30.0f, chaos); // rises? it's a drop; invert feel via short
                e.pitchEnvDecay = rangedLog (0.02f, 0.12f, 0.03f, 0.07f, chaos);
                e.filterType = 1; e.cutoff = rangedLog (800.0f, 6000.0f, 1500.0f, 4000.0f, chaos);
                e.res = ranged (0.4f, 0.95f, 0.6f, 0.85f, chaos); // resonant 'plink'
                e.ampA = 0.001f; e.ampD = ranged (0.05f, 0.3f, 0.08f, 0.18f, chaos); e.ampR = 0.1f;
                break;
            case 1: // Crackle: dusty vinyl-ish texture burst.
                e.osc1Level = 0.0f;
                e.noiseLevel = ranged (0.4f, 1.0f, 0.6f, 0.9f, chaos);
                e.noiseType = 2; // crackle/dust
                e.pitchEnvAmt = 0.0f;
                e.filterType = 2; e.cutoff = rangedLog (1000.0f, 9000.0f, 2500.0f, 6000.0f, chaos);
                e.res = ranged (0.0f, 0.4f, 0.1f, 0.3f, chaos);
                e.ampA = 0.001f; e.ampD = ranged (0.1f, 0.6f, 0.2f, 0.45f, chaos); e.ampR = 0.2f;
                break;
            case 2: // Riser: a slow upward sweep (filter opening over time).
                e.osc1Wave = 1; e.osc1Level = 0.3f;
                e.osc1Semi = ranged (-12.0f, 12.0f, -5.0f, 5.0f, chaos);
                e.noiseLevel = ranged (0.3f, 0.8f, 0.4f, 0.6f, chaos); e.noiseType = 1; // pink
                e.pitchEnvAmt = 0.0f;
                e.filterType = 0; e.cutoff = rangedLog (200.0f, 2000.0f, 400.0f, 1000.0f, chaos);
                e.res = ranged (0.2f, 0.7f, 0.3f, 0.5f, chaos);
                e.filterEnvAmt = ranged (0.6f, 1.0f, 0.8f, 1.0f, chaos); // big upward sweep
                e.ampA = ranged (0.1f, 0.6f, 0.2f, 0.4f, chaos); // slow swell
                e.ampD = 0.4f; e.ampS = 0.3f; e.ampR = 0.3f;
                e.fA = ranged (0.2f, 1.0f, 0.3f, 0.6f, chaos); e.fD = 0.5f; e.fS = 0.5f; e.fR = 0.3f;
                break;
            default: // Zap: a short metallic FM blip.
                e.osc1Wave = 0; e.osc1Level = 0.7f;
                e.osc1Semi = ranged (0.0f, 24.0f, 5.0f, 15.0f, chaos);
                e.fmAmount = ranged (0.3f, 1.0f, 0.5f, 0.9f, chaos); // metallic
                e.osc2Level = 0.6f; e.osc2Semi = ranged (5.0f, 24.0f, 10.0f, 19.0f, chaos);
                e.noiseLevel = 0.0f;
                e.pitchEnvAmt = ranged (12.0f, 48.0f, 24.0f, 40.0f, chaos);
                e.pitchEnvDecay = rangedLog (0.01f, 0.1f, 0.02f, 0.06f, chaos);
                e.filterType = 2; e.cutoff = rangedLog (1000.0f, 10000.0f, 3000.0f, 7000.0f, chaos);
                e.ampA = 0.001f; e.ampD = ranged (0.05f, 0.3f, 0.08f, 0.2f, chaos); e.ampR = 0.1f;
                break;
        }
        e.drive = vibeDrive;
        pieces[Candy] = e;
    }

    // Shared reverb/master into the tree (processor-level, applied to whole kit).
    setParam (apvts, chaos::params::reverbOn, vibeReverbOn ? 1.0f : 0.0f);
    setParam (apvts, chaos::params::reverbMix, vibeReverb);
    // A kit shares one drive character; mirror the Kick's into the global drive
    // toggle so the on-screen Drive toggle reflects the kit.
    setParam (apvts, chaos::params::driveOn, pieces[Kick].drive > 0.001f ? 1.0f : 0.0f);
    setParam (apvts, chaos::params::driveAmt, pieces[Kick].drive);

    // Normalize the kit: estimate from the loudest piece and set master gain so
    // kits aren't wildly loud/quiet between rolls (if Normalize is on).
    if (apvts.getRawParameterValue (chaos::params::normalize)->load() >= 0.5f)
    {
        float loudest = 0.05f;
        for (int i = 0; i < NumPieces; ++i)
        {
            const auto& p = pieces[i];
            float e = p.osc1Level + p.osc2Level + p.noiseLevel + p.drive * 0.6f;
            loudest = juce::jmax (loudest, e);
        }
        const float gain = juce::jlimit (0.3f, 1.0f, 0.9f / loudest);
        setParam (apvts, chaos::params::masterGain, gain);
    }
}

// ---------------------------------------------------------------------------
// Random  --  anything goes; the original flat profile.
// ---------------------------------------------------------------------------
void Randomizer::randomizeRandom (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;

    setParam (apvts, osc1Wave, (float) pickInt (0, 3));
    setParam (apvts, osc1Level, ranged (0.0f, 1.0f, 0.4f, 0.8f, chaos));
    setParam (apvts, osc1Semi, std::round (ranged (-24.0f, 24.0f, 0.0f, 0.0f, chaos)));

    setParam (apvts, osc2Wave, (float) pickInt (0, 3));
    setParam (apvts, osc2Level, ranged (0.0f, 1.0f, 0.2f, 0.6f, chaos));
    setParam (apvts, osc2Semi, std::round (ranged (-24.0f, 24.0f, -12.0f, 0.0f, chaos)));
    setParam (apvts, osc2Detune, ranged (-50.0f, 50.0f, -8.0f, 8.0f, chaos));

    setParam (apvts, filterType, (float) pickInt (0, 2));
    setParam (apvts, filterCutoff, rangedLog (60.0f, 16000.0f, 400.0f, 4000.0f, chaos));
    setParam (apvts, filterRes, ranged (0.0f, 1.0f, 0.1f, 0.5f, chaos));
    setParam (apvts, filterEnvAmt, ranged (-1.0f, 1.0f, 0.1f, 0.6f, chaos));

    setParam (apvts, ampAttack, rangedLog (0.001f, 3.0f, 0.002f, 0.1f, chaos));
    setParam (apvts, ampDecay, rangedLog (0.02f, 4.0f, 0.1f, 0.8f, chaos));
    setParam (apvts, ampSustain, ranged (0.0f, 1.0f, 0.4f, 0.9f, chaos));
    setParam (apvts, ampRelease, rangedLog (0.01f, 4.0f, 0.1f, 0.6f, chaos));

    setParam (apvts, fenvAttack, rangedLog (0.001f, 3.0f, 0.002f, 0.1f, chaos));
    setParam (apvts, fenvDecay, rangedLog (0.02f, 4.0f, 0.1f, 0.8f, chaos));
    setParam (apvts, fenvSustain, ranged (0.0f, 1.0f, 0.2f, 0.7f, chaos));
    setParam (apvts, fenvRelease, rangedLog (0.01f, 4.0f, 0.1f, 0.6f, chaos));

    setParam (apvts, lfoRate, rangedLog (0.05f, 30.0f, 0.5f, 6.0f, chaos));
    setParam (apvts, lfoToCutoff, ranged (0.0f, 1.0f, 0.0f, 0.3f, chaos));
    setParam (apvts, lfoToPitch, ranged (0.0f, 1.0f, 0.0f, 0.15f, chaos));

    setParam (apvts, monoMode, chaosChance (0.2f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, glideTime, chaosChance (0.3f, chaos)
                                    ? rangedLog (0.01f, 0.5f, 0.02f, 0.15f, chaos) : 0.001f);

    // Unison + FM add width and timbral grit.
    setParam (apvts, unisonVoices, (float) pickWeighted ({1, 3, 5, 7}, {2, 3, 2, 2}));
    setParam (apvts, unisonDetune, ranged (0.0f, 1.0f, 0.1f, 0.4f, chaos));
    setParam (apvts, unisonWidth, ranged (0.0f, 1.0f, 0.3f, 0.7f, chaos));
    setParam (apvts, fmAmount, chaosChance (0.4f, chaos)
                                   ? ranged (0.0f, 1.0f, 0.1f, 0.5f, chaos) : 0.0f);

    // Noise and pitch-env occasionally, scaled by chaos, for extra variety.
    setParam (apvts, noiseLevel, chaosChance (0.3f, chaos)
                                     ? ranged (0.0f, 1.0f, 0.1f, 0.4f, chaos) : 0.0f);
    setParam (apvts, pitchEnvAmt, chaosChance (0.3f, chaos)
                                     ? ranged (0.0f, 36.0f, 2.0f, 12.0f, chaos) : 0.0f);
    setParam (apvts, pitchEnvDecay, rangedLog (0.01f, 0.5f, 0.05f, 0.2f, chaos));

    setParam (apvts, driveOn, chaosChance (0.3f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, driveAmt, ranged (0.0f, 1.0f, 0.15f, 0.5f, chaos));
    randomizeFx (apvts, chaos, 0.35f, 0.3f, 0.3f, 0.4f);
    randomizeMod (apvts, chaos, 0.8f);
    applyGenreGlobals (apvts, chaos);
}

// ---------------------------------------------------------------------------
// Bass  --  low, mono-ish, punchy. Low octave, low-pass, short envelopes.
// ---------------------------------------------------------------------------
void Randomizer::randomizeBass (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;

    // Osc 1: saw/square/triangle favoured for low-end weight.
    setParam (apvts, osc1Wave, (float) pickWeighted ({1, 2, 3, 0}, {4, 3, 2, 1}));
    setParam (apvts, osc1Level, ranged (0.0f, 1.0f, 0.6f, 0.9f, chaos));
    // Sit low: safe = one or two octaves down.
    setParam (apvts, osc1Semi, (float) pickWeighted ({-24, -12, -12}, {1, 2, 2}));

    // Osc 2 as a sub / slight detune.
    setParam (apvts, osc2Wave, (float) pickWeighted ({0, 3, 1}, {3, 2, 1}));
    setParam (apvts, osc2Level, ranged (0.0f, 1.0f, 0.3f, 0.7f, chaos));
    setParam (apvts, osc2Semi, (float) pickWeighted ({-24, -12, 0}, {2, 3, 1}));
    setParam (apvts, osc2Detune, ranged (-30.0f, 30.0f, -5.0f, 5.0f, chaos));

    // Low-pass, cutoff kept low; chaos can open it and add resonance.
    setParam (apvts, filterType, 0.0f); // LP
    setParam (apvts, filterCutoff, rangedLog (60.0f, 3000.0f, 120.0f, 700.0f, chaos));
    setParam (apvts, filterRes, ranged (0.0f, 0.9f, 0.1f, 0.4f, chaos));
    setParam (apvts, filterEnvAmt, ranged (0.0f, 1.0f, 0.2f, 0.6f, chaos));

    // Tight amp envelope: fast attack, moderate decay, low sustain.
    setParam (apvts, ampAttack, rangedLog (0.001f, 0.08f, 0.002f, 0.015f, chaos));
    setParam (apvts, ampDecay, rangedLog (0.05f, 0.8f, 0.1f, 0.4f, chaos));
    setParam (apvts, ampSustain, ranged (0.0f, 0.9f, 0.3f, 0.7f, chaos));
    setParam (apvts, ampRelease, rangedLog (0.02f, 0.6f, 0.05f, 0.25f, chaos));

    // Snappy filter envelope for pluck/attack.
    setParam (apvts, fenvAttack, rangedLog (0.001f, 0.05f, 0.002f, 0.01f, chaos));
    setParam (apvts, fenvDecay, rangedLog (0.05f, 1.0f, 0.1f, 0.4f, chaos));
    setParam (apvts, fenvSustain, ranged (0.0f, 0.6f, 0.0f, 0.3f, chaos));
    setParam (apvts, fenvRelease, rangedLog (0.02f, 0.6f, 0.05f, 0.25f, chaos));

    // Bass is frequently mono with a little glide for that classic slide.
    setParam (apvts, monoMode, chaosChance (0.6f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, glideTime, chaosChance (0.4f, chaos)
                                    ? rangedLog (0.01f, 0.3f, 0.03f, 0.12f, chaos) : 0.001f);

    // Bass: keep the low end mono-ish (little/no unison width), optional FM
    // for growl.
    setParam (apvts, unisonVoices, (float) pickWeighted ({1, 1, 3}, {3, 2, 1}));
    setParam (apvts, unisonDetune, ranged (0.0f, 0.5f, 0.05f, 0.2f, chaos));
    setParam (apvts, unisonWidth, ranged (0.0f, 0.5f, 0.0f, 0.2f, chaos));
    setParam (apvts, fmAmount, chaosChance (0.35f, chaos)
                                   ? ranged (0.0f, 0.8f, 0.1f, 0.4f, chaos) : 0.0f);

    // Bass stays tonal: no noise, no pitch drop (reset in case a Drum roll
    // left these high).
    setParam (apvts, noiseLevel, 0.0f);
    setParam (apvts, pitchEnvAmt, chaosChance (0.15f, chaos)
                                     ? ranged (0.0f, 12.0f, 1.0f, 5.0f, chaos) : 0.0f);
    setParam (apvts, pitchEnvDecay, 0.05f);

    // Little LFO movement on bass by default.
    setParam (apvts, lfoRate, rangedLog (0.1f, 12.0f, 1.0f, 5.0f, chaos));
    setParam (apvts, lfoToCutoff, ranged (0.0f, 0.6f, 0.0f, 0.15f, chaos));
    setParam (apvts, lfoToPitch, ranged (0.0f, 0.3f, 0.0f, 0.03f, chaos));

    setParam (apvts, driveOn, chaosChance (0.45f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, driveAmt, ranged (0.0f, 0.8f, 0.15f, 0.45f, chaos));
    // Bass usually stays dry and mono-ish.
    randomizeFx (apvts, chaos, 0.1f, 0.1f, 0.15f, 0.1f);
    randomizeMod (apvts, chaos, 0.3f); // subtle movement
    applyGenreGlobals (apvts, chaos);
}

// ---------------------------------------------------------------------------
// Lead  --  bright, cutting, expressive. Open filter, longer tails, movement.
// ---------------------------------------------------------------------------
void Randomizer::randomizeLead (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;

    setParam (apvts, osc1Wave, (float) pickWeighted ({1, 2, 0, 3}, {4, 3, 2, 2}));
    setParam (apvts, osc1Level, ranged (0.0f, 1.0f, 0.5f, 0.9f, chaos));
    setParam (apvts, osc1Semi, (float) pickWeighted ({-12, 0, 0, 12}, {1, 3, 3, 1}));

    setParam (apvts, osc2Wave, (float) pickWeighted ({1, 2, 0, 3}, {3, 2, 2, 2}));
    setParam (apvts, osc2Level, ranged (0.0f, 1.0f, 0.3f, 0.7f, chaos));
    setParam (apvts, osc2Semi, (float) pickWeighted ({-12, 0, 7, 12}, {1, 3, 2, 1}));
    // Detune for width/supersaw feel.
    setParam (apvts, osc2Detune, ranged (-50.0f, 50.0f, 5.0f, 20.0f, chaos));

    // Bright: LP/BP/HP, open cutoff.
    setParam (apvts, filterType, (float) pickWeighted ({0, 1, 2}, {5, 3, 1}));
    setParam (apvts, filterCutoff, rangedLog (400.0f, 16000.0f, 1500.0f, 8000.0f, chaos));
    setParam (apvts, filterRes, ranged (0.0f, 0.95f, 0.15f, 0.5f, chaos));
    setParam (apvts, filterEnvAmt, ranged (-1.0f, 1.0f, 0.1f, 0.5f, chaos));

    // Expressive amp: a little attack, long-ish tails.
    setParam (apvts, ampAttack, rangedLog (0.001f, 0.5f, 0.005f, 0.08f, chaos));
    setParam (apvts, ampDecay, rangedLog (0.1f, 2.0f, 0.2f, 1.0f, chaos));
    setParam (apvts, ampSustain, ranged (0.3f, 1.0f, 0.6f, 0.95f, chaos));
    setParam (apvts, ampRelease, rangedLog (0.05f, 3.0f, 0.15f, 0.8f, chaos));

    setParam (apvts, fenvAttack, rangedLog (0.001f, 0.5f, 0.005f, 0.08f, chaos));
    setParam (apvts, fenvDecay, rangedLog (0.1f, 2.0f, 0.2f, 0.9f, chaos));
    setParam (apvts, fenvSustain, ranged (0.0f, 1.0f, 0.3f, 0.7f, chaos));
    setParam (apvts, fenvRelease, rangedLog (0.05f, 3.0f, 0.15f, 0.8f, chaos));

    // Leads: sometimes mono + glide for expressive solo lines.
    setParam (apvts, monoMode, chaosChance (0.35f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, glideTime, chaosChance (0.4f, chaos)
                                    ? rangedLog (0.01f, 0.4f, 0.03f, 0.15f, chaos) : 0.001f);

    // Leads: fat, wide supersaw stacks are the signature sound here.
    setParam (apvts, unisonVoices, (float) pickWeighted ({3, 5, 7}, {2, 3, 3}));
    setParam (apvts, unisonDetune, ranged (0.1f, 1.0f, 0.25f, 0.6f, chaos));
    setParam (apvts, unisonWidth, ranged (0.3f, 1.0f, 0.5f, 0.9f, chaos));
    setParam (apvts, fmAmount, chaosChance (0.35f, chaos)
                                   ? ranged (0.0f, 1.0f, 0.1f, 0.5f, chaos) : 0.0f);

    // Leads stay tonal: no noise/pitch drop.
    setParam (apvts, noiseLevel, 0.0f);
    setParam (apvts, pitchEnvAmt, 0.0f);
    setParam (apvts, pitchEnvDecay, 0.05f);

    // Leads love movement.
    setParam (apvts, lfoRate, rangedLog (0.1f, 20.0f, 3.0f, 7.0f, chaos));
    setParam (apvts, lfoToCutoff, ranged (0.0f, 1.0f, 0.05f, 0.4f, chaos));
    setParam (apvts, lfoToPitch, ranged (0.0f, 0.5f, 0.0f, 0.08f, chaos)); // vibrato

    setParam (apvts, driveOn, chaosChance (0.4f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, driveAmt, ranged (0.0f, 0.9f, 0.1f, 0.4f, chaos));
    // Leads love space and movement.
    randomizeFx (apvts, chaos, 0.5f, 0.35f, 0.5f, 0.6f);
    randomizeMod (apvts, chaos, 0.9f); // lots of movement
    applyGenreGlobals (apvts, chaos);
}

// ---------------------------------------------------------------------------
// Pluck  --  short, percussive-tonal. Fast decay, zero/low sustain.
// ---------------------------------------------------------------------------
void Randomizer::randomizePluck (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;

    setParam (apvts, osc1Wave, (float) pickWeighted ({1, 2, 3, 0}, {3, 3, 2, 2}));
    setParam (apvts, osc1Level, ranged (0.0f, 1.0f, 0.5f, 0.9f, chaos));
    setParam (apvts, osc1Semi, (float) pickWeighted ({-12, 0, 0, 12}, {1, 3, 3, 1}));

    setParam (apvts, osc2Wave, (float) pickInt (0, 3));
    setParam (apvts, osc2Level, ranged (0.0f, 1.0f, 0.2f, 0.6f, chaos));
    setParam (apvts, osc2Semi, (float) pickWeighted ({-12, 0, 12}, {1, 2, 1}));
    setParam (apvts, osc2Detune, ranged (-40.0f, 40.0f, -8.0f, 8.0f, chaos));

    setParam (apvts, filterType, (float) pickWeighted ({0, 1}, {4, 1}));
    setParam (apvts, filterCutoff, rangedLog (200.0f, 12000.0f, 800.0f, 5000.0f, chaos));
    setParam (apvts, filterRes, ranged (0.0f, 0.9f, 0.15f, 0.5f, chaos));
    // Strong downward filter sweep gives the pluck bite.
    setParam (apvts, filterEnvAmt, ranged (0.2f, 1.0f, 0.5f, 0.9f, chaos));

    // The defining trait: fast attack, short decay, near-zero sustain.
    setParam (apvts, ampAttack, rangedLog (0.001f, 0.03f, 0.001f, 0.008f, chaos));
    setParam (apvts, ampDecay, rangedLog (0.05f, 0.8f, 0.08f, 0.35f, chaos));
    setParam (apvts, ampSustain, ranged (0.0f, 0.4f, 0.0f, 0.1f, chaos));
    setParam (apvts, ampRelease, rangedLog (0.02f, 0.6f, 0.05f, 0.25f, chaos));

    setParam (apvts, fenvAttack, rangedLog (0.001f, 0.02f, 0.001f, 0.005f, chaos));
    setParam (apvts, fenvDecay, rangedLog (0.03f, 0.6f, 0.06f, 0.25f, chaos));
    setParam (apvts, fenvSustain, ranged (0.0f, 0.3f, 0.0f, 0.1f, chaos));
    setParam (apvts, fenvRelease, rangedLog (0.02f, 0.5f, 0.05f, 0.2f, chaos));

    // Plucks are polyphonic, no glide.
    setParam (apvts, monoMode, 0.0f);
    setParam (apvts, glideTime, 0.001f);

    // Plucks: some unison for width, FM gives nice metallic/bell plucks.
    setParam (apvts, unisonVoices, (float) pickWeighted ({1, 3, 5}, {2, 3, 2}));
    setParam (apvts, unisonDetune, ranged (0.0f, 0.7f, 0.1f, 0.35f, chaos));
    setParam (apvts, unisonWidth, ranged (0.0f, 1.0f, 0.3f, 0.7f, chaos));
    setParam (apvts, fmAmount, chaosChance (0.45f, chaos)
                                   ? ranged (0.0f, 1.0f, 0.15f, 0.55f, chaos) : 0.0f);

    // Plucks stay tonal.
    setParam (apvts, noiseLevel, chaosChance (0.1f, chaos)
                                     ? ranged (0.0f, 0.3f, 0.05f, 0.15f, chaos) : 0.0f);
    setParam (apvts, pitchEnvAmt, 0.0f);
    setParam (apvts, pitchEnvDecay, 0.05f);

    setParam (apvts, lfoRate, rangedLog (0.1f, 12.0f, 1.0f, 5.0f, chaos));
    setParam (apvts, lfoToCutoff, ranged (0.0f, 0.5f, 0.0f, 0.1f, chaos));
    setParam (apvts, lfoToPitch, ranged (0.0f, 0.3f, 0.0f, 0.03f, chaos));

    setParam (apvts, driveOn, chaosChance (0.3f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, driveAmt, ranged (0.0f, 0.8f, 0.1f, 0.4f, chaos));
    // Plucks shine with delay + reverb space.
    randomizeFx (apvts, chaos, 0.35f, 0.25f, 0.55f, 0.55f);
    randomizeMod (apvts, chaos, 0.5f);
    applyGenreGlobals (apvts, chaos);
}

// ---------------------------------------------------------------------------
// Drum  --  punchy percussion. Very short, zero sustain, a pitch-drop blip.
// ---------------------------------------------------------------------------
void Randomizer::randomizeDrum (juce::AudioProcessorValueTreeState& apvts, float chaos)
{
    using namespace chaos::params;

    // Decide the drum type: tonal (kick/tom) vs noisy (snare/hat). This is the
    // key to sounding like a drum instead of a synth -- the two use completely
    // different ingredients.
    const bool noisy = chaosChance (0.4f, chaos * 0.5f + 0.2f); // ~snare/hat

    if (noisy)
    {
        // --- Snare / hat: mostly filtered noise, short, often band/high-pass.
        setParam (apvts, osc1Wave, (float) pickInt (0, 3));
        setParam (apvts, osc1Level, ranged (0.0f, 0.5f, 0.1f, 0.3f, chaos)); // bit of tone
        setParam (apvts, osc1Semi, (float) pickWeighted ({-12, 0, 12}, {1, 2, 1}));
        setParam (apvts, osc2Level, 0.0f);
        setParam (apvts, osc2Semi, 0.0f);
        setParam (apvts, osc2Detune, 0.0f);

        setParam (apvts, noiseLevel, ranged (0.3f, 1.0f, 0.6f, 0.9f, chaos)); // the body
        setParam (apvts, pitchEnvAmt, 0.0f);
        setParam (apvts, pitchEnvDecay, 0.05f);

        // High-pass/band-pass for hats, more open for snares.
        setParam (apvts, filterType, (float) pickWeighted ({2, 1, 0}, {3, 2, 1}));
        setParam (apvts, filterCutoff, rangedLog (300.0f, 12000.0f, 2000.0f, 8000.0f, chaos));
        setParam (apvts, filterRes, ranged (0.0f, 0.7f, 0.1f, 0.4f, chaos));
        setParam (apvts, filterEnvAmt, ranged (-0.5f, 0.8f, 0.0f, 0.4f, chaos));

        setParam (apvts, ampAttack, rangedLog (0.0003f, 0.005f, 0.0003f, 0.002f, chaos));
        setParam (apvts, ampDecay, rangedLog (0.02f, 0.4f, 0.03f, 0.15f, chaos)); // hat=short
        setParam (apvts, ampSustain, 0.0f);
        setParam (apvts, ampRelease, rangedLog (0.01f, 0.25f, 0.02f, 0.1f, chaos));
    }
    else
    {
        // --- Kick / tom: a tonal body with a fast DOWNWARD pitch drop.
        setParam (apvts, osc1Wave, (float) pickWeighted ({0, 3}, {4, 2})); // sine/tri body
        setParam (apvts, osc1Level, ranged (0.5f, 1.0f, 0.8f, 0.95f, chaos));
        setParam (apvts, osc1Semi, (float) pickWeighted ({-36, -24, -24, -12}, {1, 3, 3, 2}));
        setParam (apvts, osc2Level, ranged (0.0f, 0.5f, 0.0f, 0.2f, chaos));
        setParam (apvts, osc2Semi, (float) pickWeighted ({-24, -12, 0}, {2, 2, 1}));
        setParam (apvts, osc2Detune, ranged (-20.0f, 20.0f, -5.0f, 5.0f, chaos));

        setParam (apvts, noiseLevel, ranged (0.0f, 0.3f, 0.0f, 0.08f, chaos)); // tiny click
        // The signature move: start +12..+36 semitones and drop in 20-120 ms.
        setParam (apvts, pitchEnvAmt, ranged (6.0f, 48.0f, 18.0f, 36.0f, chaos));
        setParam (apvts, pitchEnvDecay, rangedLog (0.01f, 0.25f, 0.03f, 0.09f, chaos));

        setParam (apvts, filterType, 0.0f); // LP
        setParam (apvts, filterCutoff, rangedLog (80.0f, 4000.0f, 300.0f, 1200.0f, chaos));
        setParam (apvts, filterRes, ranged (0.0f, 0.6f, 0.1f, 0.3f, chaos));
        setParam (apvts, filterEnvAmt, ranged (0.0f, 0.8f, 0.2f, 0.5f, chaos));

        setParam (apvts, ampAttack, rangedLog (0.0005f, 0.008f, 0.0005f, 0.002f, chaos));
        setParam (apvts, ampDecay, rangedLog (0.05f, 0.6f, 0.1f, 0.35f, chaos));
        setParam (apvts, ampSustain, 0.0f);
        setParam (apvts, ampRelease, rangedLog (0.01f, 0.3f, 0.03f, 0.15f, chaos));
    }

    // Drums: polyphonic (so hits don't cut each other), no glide, no unison.
    setParam (apvts, monoMode, 0.0f);
    setParam (apvts, glideTime, 0.001f);
    setParam (apvts, unisonVoices, 1.0f);
    setParam (apvts, unisonDetune, 0.0f);
    setParam (apvts, unisonWidth, 0.0f);
    setParam (apvts, fmAmount, chaosChance (0.3f, chaos)
                                   ? ranged (0.0f, 0.8f, 0.1f, 0.4f, chaos) : 0.0f);

    // Shared drum envelope/mod tails.
    setParam (apvts, fenvAttack, rangedLog (0.0005f, 0.008f, 0.0005f, 0.002f, chaos));
    setParam (apvts, fenvDecay, rangedLog (0.015f, 0.25f, 0.03f, 0.12f, chaos));
    setParam (apvts, fenvSustain, 0.0f);
    setParam (apvts, fenvRelease, rangedLog (0.01f, 0.2f, 0.02f, 0.08f, chaos));

    setParam (apvts, lfoRate, rangedLog (1.0f, 30.0f, 4.0f, 12.0f, chaos));
    setParam (apvts, lfoToCutoff, ranged (0.0f, 0.4f, 0.0f, 0.1f, chaos));
    setParam (apvts, lfoToPitch, ranged (0.0f, 0.3f, 0.0f, 0.02f, chaos));

    setParam (apvts, driveOn, chaosChance (0.5f, chaos) ? 1.0f : 0.0f);
    setParam (apvts, driveAmt, ranged (0.0f, 0.9f, 0.2f, 0.6f, chaos));
    // Drums mostly dry; a little reverb/delay occasionally, no chorus/phaser.
    randomizeFx (apvts, chaos, 0.05f, 0.05f, 0.2f, 0.25f);
    // Drums keep mod minimal (the hit is already shaped by the pitch env).
    randomizeMod (apvts, chaos, 0.1f);
    applyGenreGlobals (apvts, chaos);
}
