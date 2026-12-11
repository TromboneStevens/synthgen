#pragma once

/**
    Drum-kit mapping shared by the voice, processor, randomizer, and GUI.

    In Kit mode a single ChaosSynth instance behaves like a small drum
    instrument: different MIDI notes trigger different pieces, all sharing one
    rolled "vibe". The notes follow the General MIDI drum convention so the kit
    also responds to standard drum MIDI clips.
*/
namespace chaos::kit
{
    enum Piece { Kick = 0, Snare = 1, Hat = 2, NumPieces = 3 };

    // Kit trigger notes. Placed in the middle of the keyboard (C4/D4/E4) for
    // easy drawing in the piano roll and comfortable keyboard playing. In kit
    // mode a note only SELECTS the piece (pitch is fixed per piece), so the
    // exact octave is just about ergonomics.
    static constexpr int kKickNote  = 60; // C4
    static constexpr int kSnareNote = 62; // D4
    static constexpr int kHatNote   = 64; // E4

    inline const char* pieceName (int piece)
    {
        switch (piece)
        {
            case Kick:  return "Kick";
            case Snare: return "Snare";
            case Hat:   return "Hat";
            default:    return "?";
        }
    }

    inline int pieceNote (int piece)
    {
        switch (piece)
        {
            case Kick:  return kKickNote;
            case Snare: return kSnareNote;
            case Hat:   return kHatNote;
            default:    return kKickNote;
        }
    }

    /** Map an incoming MIDI note to a kit piece. Notes are routed to the
        nearest piece around C4/D4/E4 so playing nearby keys still triggers
        sensibly: <=61 -> Kick (C4/C#4), 62-63 -> Snare (D4/D#4), >=64 -> Hat. */
    inline int noteToPiece (int midiNote)
    {
        if (midiNote <= 61) return Kick;
        if (midiNote <= 63) return Snare;
        return Hat;
    }
}
