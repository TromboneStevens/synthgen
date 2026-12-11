#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

/** A sound the voice can play. One shared sound, any note triggers it. */
struct ChaosSound : public juce::SynthesiserSound
{
    bool appliesToNote (int) override    { return true; }
    bool appliesToChannel (int) override { return true; }
};

/**
    One polyphonic voice: two oscillators summed, through a state-variable
    filter driven by a dedicated filter envelope and an LFO, then an amp
    envelope and a waveshaper drive stage. Per-voice reverb/master are applied
    at the processor level.

    The voice pulls its live settings from a Params struct that the processor
    refreshes from the parameter tree each block, so turning a knob (or hitting
    randomize) is heard immediately.
*/
class ChaosVoice : public juce::SynthesiserVoice
{
public:
    /** Plain snapshot of control values, refreshed by the processor per block. */
    struct Params
    {
        int   osc1Wave = 1;   float osc1Level = 0.5f; float osc1Semi = 0.0f;
        int   osc2Wave = 1;   float osc2Level = 0.3f; float osc2Semi = 0.0f;
        float osc2Detune = 0.0f;

        int   filterType = 0; float cutoff = 1200.0f; float res = 0.3f;
        float filterEnvAmt = 0.4f;

        float ampA = 0.01f, ampD = 0.2f, ampS = 0.7f, ampR = 0.3f;
        float fA = 0.01f, fD = 0.3f, fS = 0.3f, fR = 0.3f;

        float lfoRate = 2.0f, lfoToCutoff = 0.0f, lfoToPitch = 0.0f;
        float drive = 0.0f;

        float noiseLevel = 0.0f;          // noise source level (snares/hats/texture)
        int   noiseType = 0;              // 0 white, 1 pink (dusty), 2 crackle/dust
        float pitchEnvAmt = 0.0f;         // semitones added at note start
        float pitchEnvDecay = 0.08f;      // seconds for the pitch drop

        int   unisonVoices = 1;           // 1..7 detuned copies per oscillator
        float unisonDetune = 0.2f;        // 0..1 detune spread
        float unisonWidth = 0.5f;         // 0..1 stereo spread
        float fmAmount = 0.0f;            // 0..1 osc1 -> osc2 phase modulation
        float glideTime = 0.0f;           // seconds; 0 = instant pitch

        float lfo2Rate = 4.0f, lfo2ToCutoff = 0.0f, lfo2ToPitch = 0.0f;

        // 4 mod-matrix slots: source index, destination index, depth (-1..1).
        struct ModSlot { int src = 0; int dst = 0; float depth = 0.0f; };
        ModSlot mods[4];
    };

    static constexpr int kMaxUnison = 7;

    // Mod sources / destinations (must match the choice param ordering).
    enum ModSrc  { SrcLfo1 = 0, SrcLfo2, SrcAmpEnv, SrcFiltEnv, SrcVelocity };
    enum ModDest { DstOff = 0, DstCutoff, DstPitch, DstOsc2Level, DstFM, DstPan, DstVolume };

    ChaosVoice();

    bool canPlaySound (juce::SynthesiserSound* s) override
    {
        return dynamic_cast<ChaosSound*> (s) != nullptr;
    }

    void prepare (const juce::dsp::ProcessSpec& spec);
    /** The current global patch (from the GUI knobs). Used for non-kit notes,
        and re-read live so hand-tweaking a knob is heard. */
    void setParams (const Params& p) { liveParams = p; }

    /** Supply the 3-piece drum kit and enable kit mode. When enabled, the note
        played selects which piece's params this voice uses. */
    void setKit (bool enabled, const Params* kitPieces /* [NumPieces] or null */)
    {
        kitMode = enabled;
        kit = kitPieces;
    }

    /** Immediately silence this voice with no tail-off (used on randomize). */
    void hardReset();

    void startNote (int midiNote, float velocity,
                    juce::SynthesiserSound*, int currentPitchWheel) override;
    void stopNote (float velocity, bool allowTailOff) override;
    void pitchWheelMoved (int) override {}
    void controllerMoved (int, int) override {}

    void renderNextBlock (juce::AudioBuffer<float>& output,
                          int startSample, int numSamples) override;

private:
    float waveSample (int waveType, float phase, float dt) const;

    double sampleRate = 44100.0;

    // liveParams = latest global patch from the GUI (refreshed every block).
    // params     = the snapshot this note is actually playing. For a normal
    //              note it tracks liveParams; for a kit note it is frozen to
    //              the drum piece chosen at note-on, so the per-block global
    //              refresh can't stomp it mid-hit.
    Params liveParams;
    Params params;
    bool   usingKitSnapshot = false;

    // Kit mode: when enabled, startNote picks params[piece] from this array
    // based on the note played, instead of the single global patch.
    bool kitMode = false;
    const Params* kit = nullptr;   // points to processor-owned [NumPieces] array

    // Oscillator phases (0..1), one per unison copy for each of the 2 oscs.
    float phase1 [kMaxUnison] = { 0.0f };
    float phase2 [kMaxUnison] = { 0.0f };
    float lfoPhase = 0.0f;
    float lfo2Phase = 0.0f;

    float midiNoteHz = 440.0f;       // smoothed (current) pitch for glide
    float targetHz = 440.0f;         // target pitch
    float level = 0.0f;              // note velocity gain

    // Pitch envelope: an exponential drop from +pitchEnvAmt semitones to 0,
    // retriggered on each note. This is what gives kicks/toms their "thump".
    float pitchEnvValue = 0.0f;      // current extra semitones (decays to 0)
    float pitchEnvCoeff = 0.0f;      // per-sample decay multiplier

    // Envelope values for the current sample, advanced once in the mod-matrix
    // block and reused by the cutoff and amp stages (so envs aren't advanced
    // twice per sample).
    float ampEnvCurrent = 0.0f;
    float filterEnvCurrent = 0.0f;

    juce::ADSR ampEnv, filterEnv;
    juce::ADSR::Parameters ampEnvParams, filterEnvParams;

    juce::dsp::StateVariableTPTFilter<float> filterL, filterR; // stereo (unison width)
    juce::Random noise;              // random source

    // Pink-noise filter state (Paul Kellet approximation) for 'dusty' noise.
    float pink0 = 0.0f, pink1 = 0.0f, pink2 = 0.0f;
    float nextNoise();               // returns a sample of the selected noise type

    bool active = false;
};
