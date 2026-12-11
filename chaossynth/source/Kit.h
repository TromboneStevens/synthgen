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

    static constexpr int NoPiece = -1;

    /** Map an incoming MIDI note to a kit piece, or NoPiece if the note is not
        one of the three drum keys. In Kit mode only C4/D4/E4 make sound; every
        other key is silent (the voice refuses to start). */
    inline int noteToPiece (int midiNote)
    {
        if (midiNote == kKickNote)  return Kick;
        if (midiNote == kSnareNote) return Snare;
        if (midiNote == kHatNote)   return Hat;
        return NoPiece;
    }
}
