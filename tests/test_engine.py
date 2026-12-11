import json
from pathlib import Path

import pytest

from synthgen import load_profile
from synthgen.adapters import vital_params
from synthgen.engine import generate, generate_batch

PROFILE_DIR = Path(__file__).resolve().parent.parent / "synthgen" / "profiles"
PROFILES = ["bass", "lead", "kick"]


@pytest.fixture(params=PROFILES)
def profile(request):
    return load_profile(PROFILE_DIR / f"{request.param}.json")


def test_template_is_valid_vital(tmp_path):
    from synthgen.adapters.vital import VitalPreset

    preset = VitalPreset.load_template()
    assert "settings" in preset.data
    assert "synth_version" in preset.data
    assert preset.get("osc_1_on") == 1.0
    assert preset.get("filter_1_on") == 1.0


def test_generate_is_reproducible(profile):
    r1 = generate(profile, seed=123)
    r2 = generate(profile, seed=123)
    assert r1.preset.to_json() == r2.preset.to_json()


def test_output_is_valid_json_with_structure(profile):
    result = generate(profile, seed=1)
    data = json.loads(result.preset.to_json())
    assert set(["synth_version", "preset_name", "settings"]).issubset(data)
    assert isinstance(data["settings"], dict)
    assert isinstance(data["settings"]["modulations"], list)


def test_all_values_within_vital_bounds(profile):
    # Every numeric control the generator wrote must sit inside Vital's
    # documented hard bounds -- the core "no broken patch" guarantee.
    for seed in range(50):
        result = generate(profile, seed=seed)
        for key, value in result.preset.settings.items():
            b = vital_params.bounds_for(key)
            if b is None or not isinstance(value, (int, float)):
                continue
            low, high = b
            assert low <= value <= high, f"{key}={value} out of [{low},{high}]"


def test_sampled_keys_are_applied(profile):
    result = generate(profile, seed=5)
    for key in result.sampled:
        assert key in result.preset.settings


def test_batch_count_and_distinct_seeds(profile):
    results = generate_batch(profile, count=10, seed=99)
    assert len(results) == 10
    seeds = [r.seed for r in results]
    assert len(set(seeds)) == 10  # overwhelmingly likely distinct


def test_batch_is_reproducible(profile):
    a = generate_batch(profile, count=5, seed=7)
    b = generate_batch(profile, count=5, seed=7)
    assert [r.seed for r in a] == [r.seed for r in b]


def test_resonance_drive_guardrail():
    # Force high resonance + high drive via a tiny inline profile and confirm
    # the coupling caps drive at 7 dB.
    from synthgen.schema import profile_from_dict

    p = profile_from_dict({
        "name": "T",
        "params": [
            {"key": "filter_1_resonance", "dist": "fixed", "value": 0.95},
            {"key": "distortion_drive", "dist": "fixed", "value": 18.0},
        ],
        "coupling": ["resonance_drive_guardrail"],
    })
    result = generate(p, seed=1)
    assert result.preset.get("distortion_drive") <= 7.0 + 1e-9


def test_kick_pitch_env_has_zero_sustain_and_fast_decay():
    p = load_profile(PROFILE_DIR / "kick.json")
    result = generate(p, seed=3)
    assert result.preset.get("env_2_sustain") == 0.0
    # decay stored value should correspond to 15-65 ms.
    from synthgen import units
    decay_ms = units.env_stored_to_ms(result.preset.get("env_2_decay"))
    assert 15.0 <= decay_ms <= 65.0


def test_write_and_reload(tmp_path, profile):
    result = generate(profile, seed=11)
    out = tmp_path / "p.vital"
    result.preset.save(out)
    reloaded = json.loads(out.read_text())
    assert reloaded["settings"]["osc_1_on"] == 1.0
