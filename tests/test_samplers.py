import random

import pytest

from synthgen import samplers


def test_uniform_in_range_and_reproducible():
    a = [samplers.uniform(random.Random(1), 0, 10) for _ in range(5)]
    b = [samplers.uniform(random.Random(1), 0, 10) for _ in range(5)]
    assert a == b
    rng = random.Random(0)
    for _ in range(1000):
        assert 0 <= samplers.uniform(rng, 0, 10) <= 10


def test_log_uniform_in_range_and_requires_positive():
    rng = random.Random(0)
    for _ in range(1000):
        v = samplers.log_uniform(rng, 60, 800)
        assert 60 <= v <= 800
    with pytest.raises(ValueError):
        samplers.log_uniform(rng, 0, 10)


def test_log_uniform_is_log_biased():
    # Median of a log-uniform over [1, 1000] should be ~geometric mean (~31.6),
    # far below the arithmetic midpoint (500.5).
    rng = random.Random(42)
    samples = sorted(samplers.log_uniform(rng, 1, 1000) for _ in range(5001))
    median = samples[len(samples) // 2]
    assert median < 100


def test_normal_is_clamped():
    rng = random.Random(0)
    for _ in range(5000):
        v = samplers.normal(rng, 0.0, 1.0, mean=0.5, std=5.0)
        assert 0.0 <= v <= 1.0


def test_categorical_respects_weights():
    rng = random.Random(7)
    counts = {"a": 0, "b": 0}
    for _ in range(4000):
        counts[samplers.categorical(rng, ["a", "b"], [0.9, 0.1])] += 1
    assert counts["a"] > counts["b"] * 3


def test_categorical_validates_lengths():
    rng = random.Random(0)
    with pytest.raises(ValueError):
        samplers.categorical(rng, ["a", "b"], [1.0])
