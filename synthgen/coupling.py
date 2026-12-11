"""Cross-parameter coupling rules -- the 'smart' layer.

Each rule is a function that takes the mutable ``settings`` dict of Vital
stored values plus the seeded ``rng``, and adjusts values in place to keep the
patch playable. Rules run *after* independent sampling and *before* final
safety clamping.

Rules are registered by name in :data:`COUPLING_RULES`; a profile lists the
rule names it wants under its ``coupling`` field. A rule reads and writes
Vital stored values (semitones, kQuartic times, 0..1 knobs), so it uses
:mod:`synthgen.units` when it needs to reason in human units.

Every rule returns a short human-readable note describing what it did (or why
it did nothing), which the engine collects for its generation report.
"""

from __future__ import annotations

import random
from typing import Callable

from . import units

# A coupling rule mutates settings in place and returns a description.
CouplingRule = Callable[[dict, random.Random], str]

_REGISTRY: dict[str, CouplingRule] = {}


def register(name: str) -> Callable[[CouplingRule], CouplingRule]:
    def deco(fn: CouplingRule) -> CouplingRule:
        _REGISTRY[name] = fn
        return fn

    return deco


def get_rule(name: str) -> CouplingRule:
    if name not in _REGISTRY:
        raise KeyError(
            f"unknown coupling rule '{name}' (known: {sorted(_REGISTRY)})"
        )
    return _REGISTRY[name]


def available_rules() -> list[str]:
    return sorted(_REGISTRY)


@register("resonance_drive_guardrail")
def resonance_drive_guardrail(settings: dict, rng: random.Random) -> str:
    """If filter 1 resonance > 0.7, cap distortion drive.

    Vital's ``distortion_drive`` is in dB over [0, 20]; the design doc's
    "<= 0.35" is a normalized fraction, so the cap is 0.35 * 20 = 7 dB.
    Prevents self-oscillating peaks from clipping into harsh distortion.
    """
    res = settings.get("filter_1_resonance", 0.0)
    if res > 0.7:
        cap_db = 0.35 * 20.0
        drive = settings.get("distortion_drive", 0.0)
        if drive > cap_db:
            settings["distortion_drive"] = cap_db
            return (
                f"resonance {res:.2f} > 0.70: capped distortion_drive "
                f"{drive:.1f}dB -> {cap_db:.1f}dB"
            )
        return f"resonance {res:.2f} > 0.70: drive already <= {cap_db:.1f}dB"
    return "resonance within range; drive untouched"


@register("pitch_env_coupling")
def pitch_env_coupling(settings: dict, rng: random.Random) -> str:
    """Percussive pitch blip: bind mod env 2 to pitch with fast decay.

    Sets a short decay (15-65 ms) and zero sustain on envelope 2, which the
    profile routes to oscillator pitch via a modulation. We shape the envelope
    here; the routing/amount lives in the template's modulations.
    """
    decay_ms = rng.uniform(15.0, 65.0)
    settings["env_2_decay"] = units.env_ms_to_stored(decay_ms)
    settings["env_2_sustain"] = 0.0
    settings["env_2_attack"] = units.env_ms_to_stored(0.0)
    return (
        f"pitch env (env 2): decay {decay_ms:.0f}ms, sustain 0, attack 0"
    )


@register("sub_phase_integrity")
def sub_phase_integrity(settings: dict, rng: random.Random) -> str:
    """Bass low-end phase safety.

    If oscillator 2 (used as a sub here) is on and tuned low (cutoff proxy via
    transpose <= -12 semitones), lock its unison to 1 voice and disable phase
    randomization to avoid low-frequency phase cancellation.
    """
    if settings.get("osc_2_on", 0.0) >= 0.5 and settings.get(
        "osc_2_transpose", 0.0
    ) <= -12.0:
        settings["osc_2_unison_voices"] = 1.0
        settings["osc_2_random_phase"] = 0.0
        settings["osc_2_phase"] = 0.5
        return "sub osc (osc 2) low & on: locked unison=1, phase rand=0"
    return "no low sub osc active; phase untouched"


@register("mod_depth_scaling")
def mod_depth_scaling(settings: dict, rng: random.Random) -> str:
    """Scale filter-cutoff modulation depth inversely with base cutoff.

    Looks for a modulation whose destination is ``filter_1_cutoff`` and scales
    its amount down as the base cutoff rises, so high-cutoff patches do not peg
    at the top of the range. Operates on the ``modulations`` list if present.
    """
    cutoff_semi = settings.get("filter_1_cutoff", 60.0)
    # Normalize cutoff within the stored range [8, 136] -> [0, 1].
    span = units.CUTOFF_STORED_MAX - units.CUTOFF_STORED_MIN
    norm = (cutoff_semi - units.CUTOFF_STORED_MIN) / span
    norm = min(1.0, max(0.0, norm))
    # High cutoff -> small factor; low cutoff -> near full depth.
    factor = 1.0 - 0.8 * norm

    mods = settings.get("modulations")
    if not isinstance(mods, list):
        return "no modulations list; depth scaling skipped"
    touched = 0
    for mod in mods:
        if isinstance(mod, dict) and mod.get("destination") == "filter_1_cutoff":
            if "amount" in mod and mod["amount"] is not None:
                mod["amount"] = mod["amount"] * factor
                touched += 1
    if touched:
        return (
            f"scaled {touched} filter_1_cutoff mod amount(s) by "
            f"{factor:.2f} (cutoff norm {norm:.2f})"
        )
    return "no filter_1_cutoff modulation found; nothing scaled"


def apply_coupling(
    settings: dict, rule_names: list[str], rng: random.Random
) -> list[str]:
    """Apply the named coupling rules in order, returning their notes."""
    notes = []
    for name in rule_names:
        rule = get_rule(name)
        notes.append(f"[{name}] {rule(settings, rng)}")
    return notes
