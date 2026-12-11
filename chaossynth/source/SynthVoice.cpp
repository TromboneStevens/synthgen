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
        const int piece = chaos::kit::noteToPiece (midiNote);
        if (piece == chaos::kit::NoPiece)
        {
            // Not a drum key in kit mode -> stay silent.
            clearCurrentNote();
            active = false;
            return;
        }
        params = kit[piece];
        usingKitSnapshot = true;
        // A drum's pitch is a property of the piece, not the key played: the
        // note only SELECTS the drum. Use a fixed reference (A2, ~110 Hz) so a
        // kick is the same kick whether triggered from C1 or a pad, and the
        // piece's osc semitone offsets tune it from there.
        targetHz = 110.0f;
        midiNoteHz = targetHz; // drums don't glide
    }
    else
    {
        params = liveParams;
        usingKitSnapshot = false;
        targetHz = (float) juce::MidiMessage::getMidiNoteInHertz (midiNote);
        // Glide only when a note is already sounding and glide time > 0;
        // otherwise snap so the first note of a phrase is in tune immediately.
        if (! active || params.glideTime <= 0.0001f)
            midiNoteHz = targetHz;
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
    lfo2Phase = 0.0f;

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

float ChaosVoice::nextNoise()
{
    const float w = noise.nextFloat() * 2.0f - 1.0f; // white, -1..1
    switch (params.noiseType)
    {
        case 1: // pink ('dusty', softer) -- Paul Kellet 3-pole approximation
        {
            pink0 = 0.99765f * pink0 + w * 0.0990460f;
            pink1 = 0.96300f * pink1 + w * 0.2965164f;
            pink2 = 0.57000f * pink2 + w * 1.0526913f;
            return (pink0 + pink1 + pink2 + w * 0.1848f) * 0.25f;
        }
        case 2: // crackle / dust -- sparse random impulses (vinyl-ish texture)
        {
            // Density scales with level elsewhere; here, mostly silence with
            // occasional spikes.
            return (noise.nextFloat() < 0.02f) ? w : 0.0f;
        }
        default: // white
            return w;
    }
}

float ChaosVoice::waveSample (int waveType, float phase, float dt) const
{
    // phase in [0,1), dt = phase increment per sample. Saw/square use PolyBLEP
    // to round off the discontinuities that cause aliasing ("fizz") on high
    // notes, so the synth stays clean across the keyboard.
    const float twoPi = juce::MathConstants<float>::twoPi;

    // PolyBLEP correction around a discontinuity at t (phase) with step dt.
    auto polyBlep = [dt] (float t) -> float
    {
        if (dt <= 0.0f) return 0.0f;
        if (t < dt)            { t /= dt;        return t + t - t * t - 1.0f; }
        else if (t > 1.0f - dt){ t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    };

    switch (waveType)
    {
        case 0: // sine (already band-limited)
            return std::sin (phase * twoPi);
        case 1: // saw, band-limited
        {
            float s = 2.0f * phase - 1.0f;
            s -= polyBlep (phase);
            return s;
        }
        case 2: // square, band-limited (two bleps, half-cycle apart)
        {
            float s = phase < 0.5f ? 1.0f : -1.0f;
            s += polyBlep (phase);
            float t2 = phase + 0.5f; if (t2 >= 1.0f) t2 -= 1.0f;
            s -= polyBlep (t2);
            return s;
        }
        case 3: // triangle (low aliasing already; leave naive)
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
    const float lfoInc  = params.lfoRate  / (float) sampleRate;
    const float lfo2Inc = params.lfo2Rate / (float) sampleRate;

    const float semi1 = params.osc1Semi;
    const float semi2 = params.osc2Semi + params.osc2Detune / 100.0f;

    // Unison setup: N detuned copies per osc, panned across the stereo field.
    const int   uVoices = juce::jlimit (1, kMaxUnison, params.unisonVoices);
    const float maxDetuneSemis = params.unisonDetune * 0.5f; // up to +-0.5 semitone spread
    // Normalize level so stacking copies doesn't get louder.
    const float uNorm = 1.0f / std::sqrt ((float) uVoices);

    const bool stereo = output.getNumChannels() > 1;
    auto* outL = output.getWritePointer (0, startSample);
    auto* outR = stereo ? output.getWritePointer (1, startSample) : nullptr;

    for (int s = 0; s < numSamples; ++s)
    {
        const float twoPi = juce::MathConstants<float>::twoPi;
        const float lfo  = std::sin (lfoPhase  * twoPi);
        const float lfo2 = std::sin (lfo2Phase * twoPi);
        lfoPhase  += lfoInc;  if (lfoPhase  >= 1.0f) lfoPhase  -= 1.0f;
        lfo2Phase += lfo2Inc; if (lfo2Phase >= 1.0f) lfo2Phase -= 1.0f;

        // Evaluate the mod matrix. Each slot adds depth*source to a destination
        // accumulator; destinations are applied where that param is used below.
        float modCutoff = 0.0f, modPitch = 0.0f, modOsc2 = 0.0f,
              modFM = 0.0f, modPan = 0.0f, modVol = 0.0f;
        {
            const float ampNow  = ampEnv.getNextSample();   // advance amp env once/sample
            ampEnvCurrent = ampNow;                          // cached for the amp stage
            const float filtNow = filterEnv.getNextSample();
            filterEnvCurrent = filtNow;
            const float srcVals[5] = { lfo, lfo2, ampNow, filtNow, level };
            for (auto& m : params.mods)
            {
                if (m.dst == DstOff || m.depth == 0.0f) continue;
                const float v = srcVals[juce::jlimit (0, 4, m.src)] * m.depth;
                switch (m.dst)
                {
                    case DstCutoff:    modCutoff += v; break;
                    case DstPitch:     modPitch  += v; break;
                    case DstOsc2Level: modOsc2   += v; break;
                    case DstFM:        modFM     += v; break;
                    case DstPan:       modPan    += v; break;
                    case DstVolume:    modVol    += v; break;
                    default: break;
                }
            }
        }

        const float pitchEnvSemis = pitchEnvValue;
        pitchEnvValue *= pitchEnvCoeff;

        // Glide: exponentially ramp the current pitch toward the target.
        if (midiNoteHz != targetHz)
        {
            if (params.glideTime <= 0.0001f)
                midiNoteHz = targetHz;
            else
            {
                const float coeff = std::exp (-1.0f / (params.glideTime * (float) sampleRate));
                midiNoteHz = targetHz + (midiNoteHz - targetHz) * coeff;
                if (std::abs (midiNoteHz - targetHz) < 0.01f) midiNoteHz = targetHz;
            }
        }

        // Pitch modulation: LFO1/LFO2 vibrato + matrix pitch mod (semitones).
        const float vibrato = (params.lfoToPitch * lfo + params.lfo2ToPitch * lfo2) * 0.03f;
        const float pitchModSemis = modPitch * 12.0f; // matrix depth 1.0 == +/-1 octave
        const float envFactor = std::pow (2.0f, (pitchEnvSemis + pitchModSemis) / 12.0f);
        const float base1 = midiNoteHz * std::pow (2.0f, semi1 / 12.0f) * envFactor * (1.0f + vibrato);
        const float base2 = midiNoteHz * std::pow (2.0f, semi2 / 12.0f) * envFactor * (1.0f + vibrato);

        // Matrix-modulated osc2 level and FM depth (clamped to sane ranges).
        const float osc2Lvl = juce::jlimit (0.0f, 1.5f, params.osc2Level + modOsc2);
        const float fmDepthS = juce::jlimit (0.0f, 1.0f, params.fmAmount + modFM) * 0.5f;

        float leftOsc = 0.0f, rightOsc = 0.0f;

        for (int u = 0; u < uVoices; ++u)
        {
            // Detune each copy: spread -1..+1 across the unison stack.
            const float spread = (uVoices == 1) ? 0.0f
                               : (float) u / (float) (uVoices - 1) * 2.0f - 1.0f;
            const float detune = std::pow (2.0f, spread * maxDetuneSemis / 12.0f);

            // Osc 1 (the modulator for FM).
            float& p1 = phase1[u];
            const float dt1 = base1 * detune * inc;
            p1 += dt1; if (p1 >= 1.0f) p1 -= 1.0f;
            const float o1 = waveSample (params.osc1Wave, p1, dt1);

            // Osc 2, phase-modulated by osc 1 (FM) when fmDepth > 0.
            float& p2 = phase2[u];
            const float dt2 = base2 * detune * inc;
            p2 += dt2; if (p2 >= 1.0f) p2 -= 1.0f;
            float modPhase = p2 + o1 * fmDepthS;
            modPhase -= std::floor (modPhase);               // wrap to [0,1)
            const float o2 = waveSample (params.osc2Wave, modPhase, dt2);

            const float mixed = o1 * params.osc1Level + o2 * osc2Lvl;

            // Stereo placement: unison spread + matrix pan mod.
            const float pan = juce::jlimit (-1.0f, 1.0f,
                                            spread * params.unisonWidth + modPan);
            const float lGain = std::sqrt (0.5f * (1.0f - pan));
            const float rGain = std::sqrt (0.5f * (1.0f + pan));
            leftOsc  += mixed * lGain;
            rightOsc += mixed * rGain;
        }

        leftOsc *= uNorm;
        rightOsc *= uNorm;

        // Noise source (white / pink / crackle), mono, centred.
        if (params.noiseLevel > 0.0001f)
        {
            const float n = nextNoise() * params.noiseLevel;
            leftOsc += n; rightOsc += n;
        }

        // Cutoff modulation: filter env + LFO1/LFO2 + matrix (in octaves).
        const float octaves = params.filterEnvAmt * 4.0f * filterEnvCurrent
                            + params.lfoToCutoff  * lfo  * 3.0f
                            + params.lfo2ToCutoff * lfo2 * 3.0f
                            + modCutoff * 5.0f;
        float cutoff = juce::jlimit (20.0f, (float) (sampleRate * 0.45),
                                     params.cutoff * std::pow (2.0f, octaves));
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

        // Amp: cached env * velocity * matrix volume mod.
        const float volMod = juce::jlimit (0.0f, 2.0f, 1.0f + modVol);
        const float amp = ampEnvCurrent * level * 0.4f * volMod;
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
