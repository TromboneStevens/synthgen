import math

from synthgen import units


def test_hz_semitone_roundtrip():
    for hz in [60, 250, 440, 800, 12000]:
        semi = units.hz_to_semitones(hz)
        assert math.isclose(units.semitones_to_hz(semi), hz, rel_tol=1e-9)


def test_a440_is_midi_69():
    assert math.isclose(units.hz_to_semitones(440.0), 69.0, abs_tol=1e-9)


def test_cutoff_stays_in_vital_range_for_audible_band():
    # The profiles sweep 60 Hz .. 12 kHz; all should land inside [8, 136].
    for hz in [60, 80, 400, 800, 5000, 12000]:
        stored = units.cutoff_hz_to_stored(hz)
        assert units.CUTOFF_STORED_MIN <= stored <= units.CUTOFF_STORED_MAX


def test_env_quartic_roundtrip():
    for ms in [0.2, 5, 100, 800, 4000]:
        stored = units.env_ms_to_stored(ms)
        assert math.isclose(units.env_stored_to_ms(stored), ms, rel_tol=1e-9)


def test_env_stored_matches_quartic_definition():
    # seconds = stored ** 4
    stored = units.env_seconds_to_stored(0.5)
    assert math.isclose(stored ** 4, 0.5, rel_tol=1e-12)


def test_env_max_is_about_32s():
    assert math.isclose(units.ENV_STORED_MAX ** 4, 32.0, rel_tol=1e-3)
