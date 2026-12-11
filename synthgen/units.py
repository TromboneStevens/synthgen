"""Unit conversions between human-friendly values and Vital's internal
stored parameter values.

Grounded in Vital's parameter table (``src/common/synth_parameters.cpp``):

* Filter cutoff is stored as a MIDI note number in ``[8, 136]`` semitones.
  Hz = 440 * 2 ** ((semitone - 69) / 12).
* Envelope delay/attack/hold/decay/release use the ``kQuartic`` scale: the
  stored value ``v`` in ``[0, 2.37842]`` maps to seconds as ``v ** 4`` (so the
  maximum is ~32 s). Therefore ``v = seconds ** 0.25``.
* Oscillator ``unison_detune`` and ``level`` use ``kQuadratic`` display
  scaling, but the *stored* value is still the raw number in the stated range;
  we store raw values directly, so no conversion is needed for those.

Only convert where the stored unit differs from the human unit. Everything
else (0..1 knobs, semitone transposes, voice counts) is stored as-is.
"""

from __future__ import annotations

import math

# Vital's envelope kQuartic stored range (from synth_parameters.cpp).
ENV_STORED_MIN = 0.0
ENV_STORED_MAX = 2.37842  # ** 4 ~= 32.0 seconds

# Filter cutoff stored range in MIDI semitones (from synth_parameters.cpp).
CUTOFF_STORED_MIN = 8.0
CUTOFF_STORED_MAX = 136.0

# A440 reference pitch (MIDI note 69).
_A4_HZ = 440.0
_A4_MIDI = 69.0


def hz_to_semitones(hz: float) -> float:
    """Convert a frequency in Hz to a MIDI semitone number."""
    if hz <= 0:
        raise ValueError(f"frequency must be positive, got {hz}")
    return _A4_MIDI + 12.0 * math.log2(hz / _A4_HZ)


def semitones_to_hz(semitones: float) -> float:
    """Convert a MIDI semitone number to a frequency in Hz."""
    return _A4_HZ * (2.0 ** ((semitones - _A4_MIDI) / 12.0))


def cutoff_hz_to_stored(hz: float) -> float:
    """Convert a filter cutoff in Hz to Vital's stored semitone value."""
    return hz_to_semitones(hz)


def cutoff_stored_to_hz(stored: float) -> float:
    """Convert Vital's stored cutoff semitone value back to Hz."""
    return semitones_to_hz(stored)


def env_seconds_to_stored(seconds: float) -> float:
    """Convert an envelope time in seconds to Vital's kQuartic stored value.

    seconds = stored ** 4  ->  stored = seconds ** 0.25
    """
    if seconds < 0:
        raise ValueError(f"envelope time must be >= 0, got {seconds}")
    return seconds ** 0.25


def env_stored_to_seconds(stored: float) -> float:
    """Convert a kQuartic stored envelope value back to seconds."""
    return stored ** 4


def env_ms_to_stored(ms: float) -> float:
    """Convert an envelope time in milliseconds to the kQuartic stored value."""
    return env_seconds_to_stored(ms / 1000.0)


def env_stored_to_ms(stored: float) -> float:
    """Convert a kQuartic stored envelope value back to milliseconds."""
    return env_stored_to_seconds(stored) * 1000.0
