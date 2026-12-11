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

    // General MIDI drum notes.
    static constexpr int kKickNote  = 36; // C1  (Acoustic Bass Drum / Kick)
    static constexpr int kSnareNote = 38; // D1  (Acoustic Snare)
    static constexpr int kHatNote   = 42; // F#1 (Closed Hi-Hat)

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
        nearest piece so playing around the drum zone still triggers sensibly:
        <=37 -> Kick, 38-40 -> Snare, >=41 -> Hat. */
    inline int noteToPiece (int midiNote)
    {
        if (midiNote <= 37) return Kick;
        if (midiNote <= 40) return Snare;
        return Hat;
    }
}
