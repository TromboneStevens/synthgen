#pragma once

/**
    Drum-kit mapping shared by the voice, processor, randomizer, and GUI.

    In Kit mode a single ChaosSynth instance behaves like a small drum
    instrument: different MIDI notes trigger different pieces, all sharing one
    rolled "vibe". Pieces are laid out on adjacent white keys from C4 for easy
    piano-roll drawing and pad playing.

    Pieces can be LOCKED individually: a locked piece keeps its current sound
    when you reroll, so you can keep a snare you like and reroll the rest while
    the shared vibe seed stays put.
*/
namespace chaos::kit
{
    enum Piece { Kick = 0, Snare = 1, ClosedHat = 2, OpenHat = 3, Clap = 4,
                 Candy = 5, NumPieces = 6 };

    // Trigger notes: C4..A4 (white keys), mid-keyboard for ergonomics. The note
    // only SELECTS the piece (pitch is fixed per piece).
    inline int pieceNote (int piece)
    {
        switch (piece)
        {
            case Kick:      return 60; // C4
            case Snare:     return 62; // D4
            case ClosedHat: return 64; // E4
            case OpenHat:   return 65; // F4
            case Clap:      return 67; // G4
            case Candy:     return 69; // A4 (ear candy: random texture/fx)
            default:        return 60;
        }
    }

    inline const char* pieceName (int piece)
    {
        switch (piece)
        {
            case Kick:      return "Kick";
            case Snare:     return "Snare";
            case ClosedHat: return "C.Hat";
            case OpenHat:   return "O.Hat";
            case Clap:      return "Clap";
            case Candy:     return "Candy";
            default:        return "?";
        }
    }

    static constexpr int NoPiece = -1;

    /** Map an incoming MIDI note to a kit piece, or NoPiece if the note is not
        one of the drum keys. In Kit mode only the drum keys make sound. */
    inline int noteToPiece (int midiNote)
    {
        for (int p = 0; p < NumPieces; ++p)
            if (pieceNote (p) == midiNote)
                return p;
        return NoPiece;
    }

    // The closed hat chokes the open hat (like a real hi-hat pedal): triggering
    // one cuts the other's ringing tail.
    inline bool isHat (int piece) { return piece == ClosedHat || piece == OpenHat; }
}
