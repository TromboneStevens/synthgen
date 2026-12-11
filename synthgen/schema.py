"""Declarative schema for category profiles.

A profile is a JSON document describing how to generate one sound category.
It is parsed into the dataclasses below and validated on load so malformed
profiles fail loudly with a clear message rather than producing a broken patch.

Each parameter rule names a Vital ``settings`` key, a sampling distribution,
and a human-facing range in a declared ``unit``. The engine converts the
sampled human value into Vital's stored value via :mod:`synthgen.units`.

Example rule (JSON)::

    {
      "key": "filter_1_cutoff",
      "dist": "log_uniform",
      "unit": "cutoff_hz",
      "low": 60,
      "high": 800
    }
"""

from __future__ import annotations

import json
from dataclasses import dataclass, field
from pathlib import Path
from typing import Any

# Distributions the sampler layer understands.
DISTRIBUTIONS = {"uniform", "log_uniform", "normal", "categorical", "fixed"}

# How a rule's human range maps to a Vital stored value.
#   raw         -> store the sampled number unchanged (0..1 knobs, semitones, voices)
#   cutoff_hz   -> sample in Hz, store as MIDI semitones
#   env_ms      -> sample in milliseconds, store as kQuartic value
#   env_seconds -> sample in seconds, store as kQuartic value
UNITS = {"raw", "cutoff_hz", "env_ms", "env_seconds"}


class ProfileError(ValueError):
    """Raised when a profile document is malformed."""


@dataclass
class ParamRule:
    """One parameter's generation rule."""

    key: str
    dist: str
    unit: str = "raw"
    low: float | None = None
    high: float | None = None
    mean: float | None = None
    std: float | None = None
    # categorical options are stored (raw) values; weights optional.
    choices: list[Any] = field(default_factory=list)
    weights: list[float] | None = None
    # for dist == "fixed"
    value: Any = None

    def validate(self) -> None:
        if self.dist not in DISTRIBUTIONS:
            raise ProfileError(
                f"{self.key}: unknown dist '{self.dist}' "
                f"(expected one of {sorted(DISTRIBUTIONS)})"
            )
        if self.unit not in UNITS:
            raise ProfileError(
                f"{self.key}: unknown unit '{self.unit}' "
                f"(expected one of {sorted(UNITS)})"
            )
        if self.dist in {"uniform", "log_uniform", "normal"}:
            if self.low is None or self.high is None:
                raise ProfileError(f"{self.key}: '{self.dist}' requires low and high")
            if self.high < self.low:
                raise ProfileError(f"{self.key}: high {self.high} < low {self.low}")
            if self.dist == "log_uniform" and (self.low <= 0 or self.high <= 0):
                raise ProfileError(f"{self.key}: log_uniform requires positive bounds")
        elif self.dist == "categorical":
            if not self.choices:
                raise ProfileError(f"{self.key}: categorical requires 'choices'")
            if self.weights is not None and len(self.weights) != len(self.choices):
                raise ProfileError(
                    f"{self.key}: weights/choices length mismatch "
                    f"({len(self.weights)} vs {len(self.choices)})"
                )
        elif self.dist == "fixed":
            if self.value is None:
                raise ProfileError(f"{self.key}: fixed requires 'value'")


@dataclass
class Profile:
    """A full category profile."""

    name: str
    description: str = ""
    preset_style: str = ""
    params: list[ParamRule] = field(default_factory=list)
    # Coupling rules are referenced by name; see synthgen.coupling.
    coupling: list[str] = field(default_factory=list)

    def validate(self) -> None:
        if not self.name:
            raise ProfileError("profile requires a non-empty 'name'")
        seen: set[str] = set()
        for rule in self.params:
            rule.validate()
            if rule.key in seen:
                raise ProfileError(f"duplicate rule for key '{rule.key}'")
            seen.add(rule.key)


def profile_from_dict(data: dict[str, Any]) -> Profile:
    """Build and validate a :class:`Profile` from a parsed JSON dict."""
    if "name" not in data:
        raise ProfileError("profile JSON missing 'name'")
    rules = []
    for raw in data.get("params", []):
        if "key" not in raw or "dist" not in raw:
            raise ProfileError(f"param rule missing 'key' or 'dist': {raw}")
        rules.append(
            ParamRule(
                key=raw["key"],
                dist=raw["dist"],
                unit=raw.get("unit", "raw"),
                low=raw.get("low"),
                high=raw.get("high"),
                mean=raw.get("mean"),
                std=raw.get("std"),
                choices=raw.get("choices", []),
                weights=raw.get("weights"),
                value=raw.get("value"),
            )
        )
    profile = Profile(
        name=data["name"],
        description=data.get("description", ""),
        preset_style=data.get("preset_style", ""),
        params=rules,
        coupling=data.get("coupling", []),
    )
    profile.validate()
    return profile


def load_profile(path: str | Path) -> Profile:
    """Load a profile JSON file from disk."""
    path = Path(path)
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        raise ProfileError(f"profile file not found: {path}")
    except json.JSONDecodeError as exc:
        raise ProfileError(f"profile {path} is not valid JSON: {exc}")
    return profile_from_dict(data)
