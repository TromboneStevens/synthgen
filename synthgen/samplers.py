"""Random samplers used by the preset engine.

Three distributions from the design doc, implemented on top of ``random`` so
there are no third-party dependencies. All samplers accept an explicit
``random.Random`` instance so generation is reproducible from a seed.

* ``uniform``      -- linear uniform over [low, high].
* ``log_uniform``  -- uniform in log space; for frequencies and times so
                      perceptual sweeps feel even rather than bunched at the top.
* ``normal``       -- Gaussian centred on a sweet spot, clamped to [low, high].
* ``categorical``  -- weighted choice among discrete options.
"""

from __future__ import annotations

import math
import random
from typing import Sequence


def uniform(rng: random.Random, low: float, high: float) -> float:
    """Linear uniform sample in ``[low, high]``."""
    if high < low:
        raise ValueError(f"high ({high}) < low ({low})")
    return rng.uniform(low, high)


def log_uniform(rng: random.Random, low: float, high: float) -> float:
    """Log-uniform sample in ``[low, high]``.

    Both bounds must be strictly positive. Equivalent to sampling the exponent
    uniformly and exponentiating, so each octave/decade is equally likely.
    """
    if low <= 0 or high <= 0:
        raise ValueError(f"log_uniform requires positive bounds, got [{low}, {high}]")
    if high < low:
        raise ValueError(f"high ({high}) < low ({low})")
    log_low, log_high = math.log(low), math.log(high)
    return math.exp(rng.uniform(log_low, log_high))


def normal(
    rng: random.Random,
    low: float,
    high: float,
    mean: float | None = None,
    std: float | None = None,
) -> float:
    """Gaussian sample clamped to ``[low, high]``.

    Defaults: ``mean`` is the midpoint of the range and ``std`` is a quarter of
    the range width, so ~95% of unclamped draws land inside the bounds and
    extreme values occur rarely as 'happy accidents'.
    """
    if high < low:
        raise ValueError(f"high ({high}) < low ({low})")
    if mean is None:
        mean = (low + high) / 2.0
    if std is None:
        std = (high - low) / 4.0 or 1e-9
    value = rng.gauss(mean, std)
    return min(high, max(low, value))


def categorical(
    rng: random.Random,
    choices: Sequence,
    weights: Sequence[float] | None = None,
):
    """Weighted choice among ``choices``.

    ``weights`` defaults to uniform. Lengths must match and weights must sum to
    a positive value.
    """
    if not choices:
        raise ValueError("categorical requires at least one choice")
    if weights is None:
        return rng.choice(list(choices))
    if len(weights) != len(choices):
        raise ValueError(
            f"weights length {len(weights)} != choices length {len(choices)}"
        )
    if any(w < 0 for w in weights):
        raise ValueError("weights must be non-negative")
    if sum(weights) <= 0:
        raise ValueError("weights must sum to a positive value")
    return rng.choices(list(choices), weights=list(weights), k=1)[0]
