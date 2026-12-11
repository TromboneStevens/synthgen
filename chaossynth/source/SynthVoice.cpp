#include "SynthVoice.h"
#include "Kit.h"

ChaosVoice::ChaosVoice() = default;

void ChaosVoice::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    ampEnv.setSampleRate (spec.sampleRate);
    filterEnv.setSampleRate (spec.sampleRate);

    // Each channel gets its own filter so unison stereo spread stays stereo.
    juce::dsp::ProcessSpec mono = spec;
    mono.numChannels = 1;
    filterL.prepare (mono);
    filterR.prepare (mono);
    filterL.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    filterR.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
}

void ChaosVoice::startNote (int midiNote, float velocity,
                            juce::SynthesiserSound*, int)
{
    // In kit mode, the note selects which drum piece this voice becomes, and
    // that choice is frozen for the whole note. Otherwise follow the live patch.
    if (kitMode && kit != nullptr)
    {
        params = kit[chaos::kit::noteToPiece (midiNote)];
        usingKitSnapshot = true;
        // A drum's pitch is a property of the piece, not the key played: the
        // note only SELECTS the drum. Use a fixed reference (A2, ~110 Hz) so a
        // kick is the same kick whether triggered from C1 or a pad, and the
        // piece's osc semitone offsets tune it from there.
        midiNoteHz = 110.0f;
    }
    else
    {
        params = liveParams;
        usingKitSnapshot = false;
        midiNoteHz = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
    }
    level = juce::jmax (0.1f, velocity);

    // Randomize unison copy phases so stacked voices don't all start aligned
    // (aligned phases cancel/comb; spread phases give the thick unison sound).
    for (int u = 0; u < kMaxUnison; ++u)
    {
        phase1[u] = noise.nextFloat();
        phase2[u] = noise.nextFloat();
    }
    lfoPhase = 0.0f;

    // Trigger the pitch envelope: start at +pitchEnvAmt semitones and decay
    // exponentially to 0 over pitchEnvDecay seconds (per-sample multiplier
    // reaching ~1% after the decay time).
    pitchEnvValue = params.pitchEnvAmt;
    {
        const float t = juce::jmax (0.0005f, params.pitchEnvDecay);
        pitchEnvCoeff = std::exp (-1.0f / (t * (float) sampleRate) * 4.6f); // ~99% in t
    }

    ampEnvParams  = { params.ampA, params.ampD, params.ampS, params.ampR };
    filterEnvParams = { params.fA, params.fD, params.fS, params.fR };
    ampEnv.setParameters (ampEnvParams);
    filterEnv.setParameters (filterEnvParams);

    ampEnv.noteOn();
    filterEnv.noteOn();
    active = true;
}

void ChaosVoice::stopNote (float, bool allowTailOff)
{
    if (allowTailOff)
    {
        ampEnv.noteOff();
        filterEnv.noteOff();
    }
    else
    {
        clearCurrentNote();
        active = false;
    }
}

void ChaosVoice::hardReset()
{
    ampEnv.reset();
    filterEnv.reset();
    filterL.reset();
    filterR.reset();
    active = false;
    clearCurrentNote();
}

float ChaosVoice::waveSample (int waveType, float phase) const
{
    // phase in [0,1). Naive (non-band-limited) shapes: cheap and, for a chaos
    // synth, the extra aliasing grit is a feature more than a bug.
    switch (waveType)
    {
        case 0: // sine
            return std::sin (phase * juce::MathConstants<float>::twoPi);
        case 1: // saw
            return 2.0f * phase - 1.0f;
        case 2: // square
            return phase < 0.5f ? 1.0f : -1.0f;
        case 3: // triangle
            return 4.0f * std::abs (phase - 0.5f) - 1.0f;
        default:
            return 0.0f;
    }
}

void ChaosVoice::renderNextBlock (juce::AudioBuffer<float>& output,
                                  int startSample, int numSamples)
{
    if (! active)
        return;

    // A non-kit note tracks the live knobs so hand-tweaking is heard. A kit
    // note keeps its frozen piece snapshot so the per-block global refresh
    // can't change it mid-hit.
    if (! usingKitSnapshot)
        params = liveParams;

    // Keep filter envelope params in sync.
    ampEnvParams  = { params.ampA, params.ampD, params.ampS, params.ampR };
    filterEnvParams = { params.fA, params.fD, params.fS, params.fR };
    ampEnv.setParameters (ampEnvParams);
    filterEnv.setParameters (filterEnvParams);

    const auto fType = params.filterType == 1 ? juce::dsp::StateVariableTPTFilterType::bandpass
                     : params.filterType == 2 ? juce::dsp::StateVariableTPTFilterType::highpass
                                              : juce::dsp::StateVariableTPTFilterType::lowpass;
    filterL.setType (fType); filterR.setType (fType);
    const float resonance = juce::jlimit (0.05f, 1.0f, params.res) * 1.4f + 0.1f;
    filterL.setResonance (resonance); filterR.setResonance (resonance);

    const float inc = 1.0f / (float) sampleRate;
    const float lfoInc = params.lfoRate / (float) sampleRate;

    const float semi1 = params.osc1Semi;
    const float semi2 = params.osc2Semi + params.osc2Detune / 100.0f;

    // Unison setup: N detuned copies per osc, panned across the stereo field.
    const int   uVoices = juce::jlimit (1, kMaxUnison, params.unisonVoices);
    const float maxDetuneSemis = params.unisonDetune * 0.5f; // up to +-0.5 semitone spread
    const float fmDepth = params.fmAmount * 0.5f;            // osc1 -> osc2 phase mod
    // Normalize level so stacking copies doesn't get louder.
    const float uNorm = 1.0f / std::sqrt ((float) uVoices);

    const bool stereo = output.getNumChannels() > 1;
    auto* outL = output.getWritePointer (0, startSample);
    auto* outR = stereo ? output.getWritePointer (1, startSample) : nullptr;

    for (int s = 0; s < numSamples; ++s)
    {
        const float lfo = std::sin (lfoPhase * juce::MathConstants<float>::twoPi);
        lfoPhase += lfoInc; if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        const float pitchEnvSemis = pitchEnvValue;
        pitchEnvValue *= pitchEnvCoeff;

        const float pitchMod = params.lfoToPitch * lfo * 0.03f;
        const float envFactor = std::pow (2.0f, pitchEnvSemis / 12.0f);
        const float base1 = midiNoteHz * std::pow (2.0f, semi1 / 12.0f) * envFactor * (1.0f + pitchMod);
        const float base2 = midiNoteHz * std::pow (2.0f, semi2 / 12.0f) * envFactor * (1.0f + pitchMod);

        float leftOsc = 0.0f, rightOsc = 0.0f;

        for (int u = 0; u < uVoices; ++u)
        {
            // Detune each copy: spread -1..+1 across the unison stack.
            const float spread = (uVoices == 1) ? 0.0f
                               : (float) u / (float) (uVoices - 1) * 2.0f - 1.0f;
            const float detune = std::pow (2.0f, spread * maxDetuneSemis / 12.0f);

            // Osc 1 (the modulator for FM).
            float& p1 = phase1[u];
            p1 += base1 * detune * inc; if (p1 >= 1.0f) p1 -= 1.0f;
            const float o1 = waveSample (params.osc1Wave, p1);

            // Osc 2, phase-modulated by osc 1 (FM) when fmDepth > 0.
            float& p2 = phase2[u];
            p2 += base2 * detune * inc; if (p2 >= 1.0f) p2 -= 1.0f;
            float modPhase = p2 + o1 * fmDepth;
            modPhase -= std::floor (modPhase);               // wrap to [0,1)
            const float o2 = waveSample (params.osc2Wave, modPhase);

            const float mixed = o1 * params.osc1Level + o2 * params.osc2Level;

            // Stereo placement for this copy (width 0 = centred, 1 = fully spread).
            const float pan = spread * params.unisonWidth;   // -1..+1
            const float lGain = std::sqrt (0.5f * (1.0f - pan));
            const float rGain = std::sqrt (0.5f * (1.0f + pan));
            leftOsc  += mixed * lGain;
            rightOsc += mixed * rGain;
        }

        leftOsc *= uNorm;
        rightOsc *= uNorm;

        // Noise (mono, centred).
        if (params.noiseLevel > 0.0001f)
        {
            const float n = (noise.nextFloat() * 2.0f - 1.0f) * params.noiseLevel;
            leftOsc += n; rightOsc += n;
        }

        // Cutoff modulation (shared by both channel filters).
        const float fEnv = filterEnv.getNextSample();
        float cutoff = params.cutoff * std::pow (2.0f,
                           params.filterEnvAmt * 4.0f * fEnv + params.lfoToCutoff * lfo * 3.0f);
        cutoff = juce::jlimit (20.0f, (float) (sampleRate * 0.45), cutoff);
        filterL.setCutoffFrequency (cutoff);
        filterR.setCutoffFrequency (cutoff);

        float l = filterL.processSample (0, leftOsc);
        float r = stereo ? filterR.processSample (0, rightOsc) : l;

        // Waveshaper drive.
        if (params.drive > 0.0001f)
        {
            const float k = 1.0f + params.drive * 20.0f;
            l = juce::jmap (params.drive, l, std::tanh (l * k));
            r = juce::jmap (params.drive, r, std::tanh (r * k));
        }

        const float amp = ampEnv.getNextSample() * level * 0.4f;
        l *= amp; r *= amp;

        outL[s] += l;
        if (outR) outR[s] += r;

        if (! ampEnv.isActive())
        {
            clearCurrentNote();
            active = false;
            break;
        }
    }
}
