#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

/**
    Single source of truth for every plugin parameter.

    Parameter IDs are plain strings used by both the DSP (to read values) and
    the randomizer (to write values). Keeping them in one place means the
    processor, editor, and randomizer can never drift out of sync.

    The synth is intentionally compact for a first version: two oscillators, a
    state-variable filter with its own envelope, an amp envelope, one LFO, and
    two always-available effects. It is enough to produce wildly varied timbres
    once the randomizer is let loose, and small enough to finish and build.
*/
namespace chaos::params
{
    // Oscillators ----------------------------------------------------------
    static constexpr auto osc1Wave      = "osc1_wave";      // 0=sine 1=saw 2=square 3=triangle
    static constexpr auto osc1Level     = "osc1_level";     // 0..1
    static constexpr auto osc1Semi      = "osc1_semi";      // -24..24 semitones

    static constexpr auto osc2Wave      = "osc2_wave";
    static constexpr auto osc2Level     = "osc2_level";
    static constexpr auto osc2Semi      = "osc2_semi";
    static constexpr auto osc2Detune    = "osc2_detune";    // -50..50 cents

    // Filter ---------------------------------------------------------------
    static constexpr auto filterType    = "filter_type";    // 0=LP 1=BP 2=HP
    static constexpr auto filterCutoff  = "filter_cutoff";  // Hz (log)
    static constexpr auto filterRes     = "filter_res";     // 0..1
    static constexpr auto filterEnvAmt  = "filter_env_amt"; // -1..1 (bipolar)

    // Amp envelope ---------------------------------------------------------
    static constexpr auto ampAttack     = "amp_attack";     // seconds
    static constexpr auto ampDecay      = "amp_decay";
    static constexpr auto ampSustain    = "amp_sustain";    // 0..1
    static constexpr auto ampRelease    = "amp_release";

    // Filter envelope ------------------------------------------------------
    static constexpr auto fenvAttack    = "fenv_attack";
    static constexpr auto fenvDecay     = "fenv_decay";
    static constexpr auto fenvSustain   = "fenv_sustain";
    static constexpr auto fenvRelease   = "fenv_release";

    // LFO ------------------------------------------------------------------
    static constexpr auto lfoRate       = "lfo_rate";       // Hz (log)
    static constexpr auto lfoToCutoff   = "lfo_to_cutoff";  // 0..1
    static constexpr auto lfoToPitch    = "lfo_to_pitch";   // 0..1

    // Unison: stack detuned copies of the oscillators for a huge, wide sound.
    static constexpr auto unisonVoices  = "unison_voices";  // 1..7 copies per osc
    static constexpr auto unisonDetune  = "unison_detune";  // 0..1 spread of detuning
    static constexpr auto unisonWidth   = "unison_width";   // 0..1 stereo spread

    // FM: osc 1 modulates osc 2's phase -> metallic / bell / gritty tones.
    static constexpr auto fmAmount      = "fm_amount";      // 0..1

    // Voice behaviour ------------------------------------------------------
    static constexpr auto monoMode      = "mono_mode";      // bool: 1 voice, legato
    static constexpr auto glideTime     = "glide_time";     // seconds (portamento)

    // LFO 1 tempo sync -----------------------------------------------------
    static constexpr auto lfoSync       = "lfo_sync";       // bool: snap rate to tempo
    static constexpr auto lfoDivision   = "lfo_division";   // choice: musical division

    // Second LFO -----------------------------------------------------------
    static constexpr auto lfo2Rate      = "lfo2_rate";      // Hz (log)
    static constexpr auto lfo2ToCutoff  = "lfo2_to_cutoff"; // 0..1
    static constexpr auto lfo2ToPitch   = "lfo2_to_pitch";  // 0..1
    static constexpr auto lfo2Sync      = "lfo2_sync";      // bool
    static constexpr auto lfo2Division  = "lfo2_division";  // choice

    // Musical divisions for synced LFOs (index order used by the choice param).
    // Cycle length in beats (quarter notes): longest -> shortest.
    static constexpr int kNumDivisions = 7;
    inline float divisionBeats (int idx)
    {
        switch (idx)
        {
            case 0: return 4.0f;   // 1/1 (whole note = 4 beats)
            case 1: return 2.0f;   // 1/2
            case 2: return 1.0f;   // 1/4
            case 3: return 0.5f;   // 1/8
            case 4: return 0.25f;  // 1/16
            case 5: return 1.0f / 3.0f * 2.0f; // 1/4 triplet (~0.667)
            case 6: return 0.75f;  // 1/8 dotted
            default: return 1.0f;
        }
    }

    // Modulation matrix: 4 slots. Each = source + destination + depth.
    // Sources:      0 LFO1  1 LFO2  2 AmpEnv  3 FilterEnv  4 Velocity
    // Destinations: 0 Off   1 Cutoff 2 Pitch  3 Osc2 Level 4 FM  5 Pan  6 Volume
    static constexpr int   kNumModSlots = 4;
    static constexpr auto  modSrcFmt    = "mod%d_src";      // choice
    static constexpr auto  modDstFmt    = "mod%d_dst";      // choice
    static constexpr auto  modDepthFmt  = "mod%d_depth";    // -1..1

    // Noise + pitch envelope (the two ingredients that make real percussion) -
    static constexpr auto noiseLevel    = "noise_level";    // 0..1 noise source
    static constexpr auto noiseType     = "noise_type";     // choice: White/Pink/Crackle
    static constexpr auto pitchEnvAmt   = "pitch_env_amt";  // semitones added at note start, decays to 0
    static constexpr auto pitchEnvDecay = "pitch_env_decay";// seconds (the kick "drop" time)

    // Effects --------------------------------------------------------------
    // Each effect has an on/off toggle plus its amount. The toggle bypasses
    // without disturbing the amount, so you can audition the dry synth and
    // flip the effect back on to exactly the value the dice rolled.
    static constexpr auto driveOn       = "drive_on";       // bool
    static constexpr auto driveAmt      = "drive_amt";      // 0..1 waveshaper drive
    static constexpr auto chorusOn      = "chorus_on";      // bool
    static constexpr auto chorusMix     = "chorus_mix";     // 0..1
    static constexpr auto phaserOn      = "phaser_on";      // bool
    static constexpr auto phaserMix     = "phaser_mix";     // 0..1
    static constexpr auto delayOn       = "delay_on";       // bool
    static constexpr auto delayMix      = "delay_mix";      // 0..1
    static constexpr auto delayTime     = "delay_time";     // seconds
    static constexpr auto delayFeedback = "delay_feedback"; // 0..1
    static constexpr auto reverbOn      = "reverb_on";      // bool
    static constexpr auto reverbMix     = "reverb_mix";     // 0..1

    // Master ---------------------------------------------------------------
    static constexpr auto masterGain    = "master_gain";    // 0..1
    // When on, randomize sets master gain from a loudness estimate so patches
    // land in a consistent range (no super-loud or near-silent rolls).
    static constexpr auto normalize     = "normalize";      // bool

    // Meta -----------------------------------------------------------------
    // Chaos is not a DSP parameter; it only scales how extreme the randomizer
    // goes. Kept in the tree so its position is saved with the preset.
    static constexpr auto chaos         = "chaos";          // 0..1

    /** Builds the full parameter layout for the AudioProcessorValueTreeState. */
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
}
