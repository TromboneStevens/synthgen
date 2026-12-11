"""Build a minimal, valid baseline default.vital template.

Writes synthgen/templates/default.vital with a flat settings dict populated
from Vital's documented default values, plus empty modulations/lfos and two
oscillators enabled with a basic low-pass filter routed. This is the
"verified baseline patch" the design calls for: valid routing, safe master
gain, clean voice settings.

Defaults transcribed from Vital source (synth_parameters.cpp). Run from repo
root:  python scripts/build_template.py
"""

from __future__ import annotations

import json
from pathlib import Path

NUM_OSC = 3
NUM_FILTER = 2
NUM_ENV = 6
NUM_LFO = 8

# Group defaults (suffix -> stored default), from Vital's parameter table.
OSC_DEFAULTS = {
    "on": 0.0,
    "transpose": 0.0,
    "transpose_quantize": 0.0,
    "tune": 0.0,
    "pan": 0.0,
    "stack_style": 0.0,
    "unison_detune": 4.472135955,
    "unison_voices": 1.0,
    "unison_blend": 0.8,
    "detune_power": 1.5,
    "detune_range": 2.0,
    "level": 0.70710678119,
    "midi_track": 1.0,
    "smooth_interpolation": 0.0,
    "spectral_unison": 1.0,
    "wave_frame": 0.0,
    "frame_spread": 0.0,
    "stereo_spread": 1.0,
    "phase": 0.5,
    "distortion_phase": 0.5,
    "random_phase": 1.0,
    "distortion_type": 0.0,
    "distortion_amount": 0.5,
    "distortion_spread": 0.0,
    "spectral_morph_type": 0.0,
    "spectral_morph_amount": 0.5,
    "spectral_morph_spread": 0.0,
    "destination": 0.0,
    "view_2d": 1.0,
}

FILTER_DEFAULTS = {
    "mix": 1.0,
    "cutoff": 60.0,
    "resonance": 0.5,
    "drive": 0.0,
    "blend": 0.0,
    "style": 0.0,
    "model": 0.0,
    "on": 0.0,
    "blend_transpose": 42.0,
    "keytrack": 0.0,
    "formant_x": 0.5,
    "formant_y": 0.5,
    "formant_transpose": 0.0,
    "formant_resonance": 0.85,
    "formant_spread": 0.0,
    "osc1_input": 0.0,
    "osc2_input": 0.0,
    "osc3_input": 0.0,
    "sample_input": 0.0,
    "filter_input": 0.0,
}

ENV_DEFAULTS = {
    "delay": 0.0,
    "attack": 0.1495,
    "hold": 0.0,
    "decay": 1.0,
    "release": 0.5476,
    "attack_power": 0.0,
    "decay_power": -2.0,
    "release_power": -2.0,
    "sustain": 1.0,
}

GLOBAL_DEFAULTS = {
    "polyphony": 8.0,
    "legato": 0.0,
    "voice_amplitude": 1.0,
    "voice_transpose": 0.0,
    "voice_tune": 0.0,
    "voice_priority": 0.0,
    "pitch_bend_range": 2.0,
    "distortion_on": 0.0,
    "distortion_type": 0.0,
    "distortion_drive": 0.0,
    "distortion_mix": 1.0,
    "portamento_time": -10.0,
    "portamento_slope": 0.0,
    "portamento_force": 0.0,
    "portamento_scale": 0.0,
    "velocity_track": 0.0,
    "bypass": 0.0,
    "mod_wheel": 0.0,
    "pitch_wheel": 0.0,
    "beats_per_minute": 2.0,
}


def build_settings() -> dict:
    settings: dict = {}
    settings.update(GLOBAL_DEFAULTS)

    for i in range(1, NUM_OSC + 1):
        for suffix, val in OSC_DEFAULTS.items():
            settings[f"osc_{i}_{suffix}"] = val
    for i in range(1, NUM_FILTER + 1):
        for suffix, val in FILTER_DEFAULTS.items():
            settings[f"filter_{i}_{suffix}"] = val
    for i in range(1, NUM_ENV + 1):
        for suffix, val in ENV_DEFAULTS.items():
            settings[f"env_{i}_{suffix}"] = val

    # Baseline voice: osc 1 on, filter 1 on and taking osc 1 input.
    settings["osc_1_on"] = 1.0
    settings["filter_1_on"] = 1.0
    settings["filter_1_osc1_input"] = 1.0

    # Empty-but-present nested structures. A real factory patch has richer
    # wavetable content; an empty keyframe list is valid and renders a basic
    # wave. modulations holds routings coupling rules may scale.
    settings["modulations"] = [
        {"source": "env_2", "destination": "", "line_mapping": None}
        for _ in range(64)
    ]
    # Reset to truly empty routings (source empty = inactive).
    settings["modulations"] = [
        {"source": "", "destination": ""} for _ in range(64)
    ]
    settings["lfos"] = [
        {
            "name": "LFO %d" % (i + 1),
            "num_points": 3,
            "points": [0.0, 1.0, 0.5, 0.0, 1.0, 1.0],
            "powers": [0.0, 0.0, 0.0],
            "smooth": False,
        }
        for i in range(NUM_LFO)
    ]
    settings["wavetables"] = []
    settings["sample"] = {
        "name": "",
        "sample_rate": 44100,
        "length": 0,
        "random_values": [],
    }
    return settings


def main() -> None:
    preset = {
        "synth_version": "1.5.5",
        "preset_name": "synthgen default",
        "author": "synthgen",
        "comments": "Baseline template for synthgen preset generation.",
        "preset_style": "",
        "macro1": "MACRO 1",
        "macro2": "MACRO 2",
        "macro3": "MACRO 3",
        "macro4": "MACRO 4",
        "settings": build_settings(),
    }
    out = Path(__file__).resolve().parent.parent / "synthgen" / "templates"
    out.mkdir(parents=True, exist_ok=True)
    target = out / "default.vital"
    target.write_text(json.dumps(preset, separators=(",", ":")), encoding="utf-8")
    print(f"wrote {target} ({target.stat().st_size} bytes, "
          f"{len(preset['settings'])} settings keys)")


if __name__ == "__main__":
    main()
