#include "SynthVoice.h"
#include "Kit.h"

ChaosVoice::ChaosVoice() = default;

void ChaosVoice::prepare (const juce::dsp::ProcessSpec& spec)
{
    sampleRate = spec.sampleRate;
    ampEnv.setSampleRate (spec.sampleRate);
    filterEnv.setSampleRate (spec.sampleRate);

    filter.prepare (spec);
    filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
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

    phase1 = phase2 = 0.0f;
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
    filter.reset();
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

    filter.setResonance (juce::jlimit (0.05f, 1.0f, params.res) * 1.4f + 0.1f);
    switch (params.filterType)
    {
        case 1: filter.setType (juce::dsp::StateVariableTPTFilterType::bandpass); break;
        case 2: filter.setType (juce::dsp::StateVariableTPTFilterType::highpass); break;
        default: filter.setType (juce::dsp::StateVariableTPTFilterType::lowpass); break;
    }

    const float inc1 = 1.0f / (float) sampleRate;
    const float lfoInc = params.lfoRate / (float) sampleRate;

    const float semi1 = params.osc1Semi;
    const float semi2 = params.osc2Semi + params.osc2Detune / 100.0f;

    for (int s = 0; s < numSamples; ++s)
    {
        // LFO (bipolar sine).
        const float lfo = std::sin (lfoPhase * juce::MathConstants<float>::twoPi);
        lfoPhase += lfoInc;
        if (lfoPhase >= 1.0f) lfoPhase -= 1.0f;

        // Pitch envelope (decaying extra semitones) -> the percussion "drop".
        const float pitchEnvSemis = pitchEnvValue;
        pitchEnvValue *= pitchEnvCoeff;

        // Pitch: base note + per-osc semitone offset + pitch env + LFO vibrato.
        const float pitchMod = params.lfoToPitch * lfo * 0.03f; // up to ~3% (~half semitone)
        const float envFactor = std::pow (2.0f, pitchEnvSemis / 12.0f);
        const float f1 = midiNoteHz * std::pow (2.0f, (semi1) / 12.0f) * envFactor * (1.0f + pitchMod);
        const float f2 = midiNoteHz * std::pow (2.0f, (semi2) / 12.0f) * envFactor * (1.0f + pitchMod);

        phase1 += f1 * inc1; if (phase1 >= 1.0f) phase1 -= 1.0f;
        phase2 += f2 * inc1; if (phase2 >= 1.0f) phase2 -= 1.0f;

        float sample = waveSample (params.osc1Wave, phase1) * params.osc1Level
                     + waveSample (params.osc2Wave, phase2) * params.osc2Level;

        // White-noise source (snares / hats) -> through the same filter.
        if (params.noiseLevel > 0.0001f)
            sample += (noise.nextFloat() * 2.0f - 1.0f) * params.noiseLevel;

        // Filter envelope + LFO modulate cutoff (in log/octave space).
        const float fEnv = filterEnv.getNextSample();
        float cutoff = params.cutoff;
        const float octaves = params.filterEnvAmt * 4.0f * fEnv
                            + params.lfoToCutoff * lfo * 3.0f;
        cutoff *= std::pow (2.0f, octaves);
        cutoff = juce::jlimit (20.0f, (float) (sampleRate * 0.45), cutoff);
        filter.setCutoffFrequency (cutoff);

        sample = filter.processSample (0, sample);

        // Waveshaper drive (tanh), dry/wet by drive amount.
        if (params.drive > 0.0001f)
        {
            const float driven = std::tanh (sample * (1.0f + params.drive * 20.0f));
            sample = juce::jmap (params.drive, sample, driven);
        }

        const float amp = ampEnv.getNextSample();
        sample *= amp * level * 0.4f;

        for (int ch = 0; ch < output.getNumChannels(); ++ch)
            output.addSample (ch, startSample + s, sample);

        if (! ampEnv.isActive())
        {
            clearCurrentNote();
            active = false;
            break;
        }
    }
}
