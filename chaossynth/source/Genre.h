#pragma once

/**
    Genre bias layer.

    A Genre is not a separate randomizer -- it is a set of biases the existing
    category randomizers consult so every roll (kick, bass, lead, kit) leans
    toward one style. Pick a genre once and the whole synth feels like that
    style; the category buttons still choose WHAT you make, the genre chooses
    the STYLE it is made in.

    Each field nudges ranges the randomizer already uses. Values are chosen so
    None == the original neutral behaviour.
*/
namespace chaos::genre
{
    enum Genre { None = 0, House, Hardstyle, LoFi, NumGenres };

    inline const char* name (int g)
    {
        switch (g)
        {
            case House:     return "House";
            case Hardstyle: return "Hardstyle";
            case LoFi:      return "Lo-Fi";
            default:        return "None";
        }
    }

    struct Profile
    {
        // --- global tone ---
        float driveBias;      // added to drive amounts (0 = none)
        float driveProb;      // extra probability that drive is engaged
        float reverbBias;     // scales reverb amount/probability
        float cutoffScale;    // multiplies filter cutoffs (<1 = darker)
        float detuneBias;     // added unison detune (0..1)
        float movementBias;   // scales mod-matrix / LFO movement
        bool  preferSyncedLfo;// bias LFO tempo-sync on

        // --- drum kick character ---
        float kickPitchDropScale; // multiplies kick pitch-env amount
        float kickDecayScale;     // multiplies kick amp decay (long = boomy)
        float kickDriveBias;      // extra drive baked into the kick
        bool  kickReverseTail;    // Hardstyle-style distorted pitch-down tail
    };

    inline Profile profile (int g)
    {
        switch (g)
        {
            case House:
                // Punchy, short, warm, classic. Clean-ish with some space.
                return { 0.1f, 0.2f, 1.0f, 1.0f, 0.1f, 0.6f, true,
                         1.0f, 0.9f, 0.15f, false };
            case Hardstyle:
                // Hard, dark, massively distorted; long distorted kick tail.
                return { 0.5f, 0.6f, 0.4f, 0.8f, 0.05f, 0.4f, false,
                         1.3f, 1.6f, 0.6f, true };
            case LoFi:
                // Soft, filtered, dusty, detuned, lots of wobble/character.
                return { 0.1f, 0.2f, 1.2f, 0.55f, 0.5f, 0.9f, false,
                         0.8f, 1.2f, 0.1f, false };
            default: // None -- neutral, original behaviour.
                return { 0.0f, 0.0f, 1.0f, 1.0f, 0.0f, 1.0f, false,
                         1.0f, 1.0f, 0.0f, false };
        }
    }
}
