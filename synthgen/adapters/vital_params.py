"""Hard parameter bounds for Vital, transcribed from Vital's source
(``src/common/synth_parameters.cpp``, GPL-3.0, github.com/mtytel/vital).

Values are ``(min, max)`` on the *stored* value. Indexed (discrete) params are
still floats in the saved JSON. Osc/filter/env params are defined per-group in
Vital and expanded with numeric prefixes (``osc_1_``, ``filter_2_``,
``env_3_`` ...); :func:`bounds_for` reconstructs those so we do not have to
list every index by hand.

This table is used only to *clamp* generated values into the legal range as a
final safety net. It is not exhaustive; unknown keys are passed through
unclamped (the template already holds a valid default for them).

Content was transcribed for compliance with licensing restrictions.
"""

from __future__ import annotations

# Global (non-indexed) controls we touch or clamp.
_GLOBAL_BOUNDS: dict[str, tuple[float, float]] = {
    "polyphony": (1.0, 31.0),
    "legato": (0.0, 1.0),
    "voice_amplitude": (0.0, 1.0),
    "voice_transpose": (-48.0, 48.0),
    "voice_tune": (-1.0, 1.0),
    "distortion_on": (0.0, 1.0),
    "distortion_type": (0.0, 5.0),
    "distortion_drive": (0.0, 20.0),  # Distortion::kMin/kMaxDrive (dB)
    "distortion_mix": (0.0, 1.0),
    "portamento_time": (-10.0, 4.0),
}

# Per-group bounds; prefix is added by bounds_for().
_OSC_BOUNDS: dict[str, tuple[float, float]] = {
    "on": (0.0, 1.0),
    "transpose": (-48.0, 48.0),
    "tune": (-1.0, 1.0),
    "pan": (-1.0, 1.0),
    "unison_detune": (0.0, 10.0),
    "unison_voices": (1.0, 16.0),
    "unison_blend": (0.0, 1.0),
    "level": (0.0, 1.0),
    "phase": (0.0, 1.0),
    "random_phase": (0.0, 1.0),
    "wave_frame": (0.0, 256.0),  # kNumOscillatorWaveFrames - 1
    "stereo_spread": (0.0, 1.0),
    "distortion_amount": (0.0, 1.0),
    # Oscillator output routing: 0 = Filter 1, 1 = Filter 2, ... through the
    # source-destinations and effect slots. Upper bound is conservative.
    "destination": (0.0, 13.0),
}

_FILTER_BOUNDS: dict[str, tuple[float, float]] = {
    "mix": (0.0, 1.0),
    "cutoff": (8.0, 136.0),
    "resonance": (0.0, 1.0),
    "drive": (0.0, 20.0),
    "blend": (0.0, 2.0),
    "style": (0.0, 9.0),
    "model": (0.0, 7.0),  # kNumFilterModels - 1
    "on": (0.0, 1.0),
    "keytrack": (-1.0, 1.0),
}

_ENV_BOUNDS: dict[str, tuple[float, float]] = {
    "delay": (0.0, 1.4142135624),
    "attack": (0.0, 2.37842),
    "hold": (0.0, 1.4142135624),
    "decay": (0.0, 2.37842),
    "release": (0.0, 2.37842),
    "sustain": (0.0, 1.0),
    "attack_power": (-20.0, 20.0),
    "decay_power": (-20.0, 20.0),
    "release_power": (-20.0, 20.0),
}

_GROUPS = {
    "osc": _OSC_BOUNDS,
    "filter": _FILTER_BOUNDS,
    "env": _ENV_BOUNDS,
}


def bounds_for(key: str) -> tuple[float, float] | None:
    """Return ``(min, max)`` for a Vital stored key, or ``None`` if unknown.

    Handles both global keys and ``<group>_<index>_<suffix>`` keys.
    """
    if key in _GLOBAL_BOUNDS:
        return _GLOBAL_BOUNDS[key]
    parts = key.split("_", 2)
    if len(parts) == 3:
        group, _index, suffix = parts
        group_table = _GROUPS.get(group)
        if group_table and suffix in group_table:
            return group_table[suffix]
    return None


def clamp(key: str, value: float) -> tuple[float, bool]:
    """Clamp ``value`` to the known bounds for ``key``.

    Returns ``(clamped_value, was_clamped)``. Non-numeric values and unknown
    keys pass through unchanged.
    """
    if not isinstance(value, (int, float)) or isinstance(value, bool):
        return value, False
    b = bounds_for(key)
    if b is None:
        return value, False
    low, high = b
    clamped = min(high, max(low, value))
    return clamped, clamped != value
