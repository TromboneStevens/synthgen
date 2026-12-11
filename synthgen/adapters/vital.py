"""Vital (.vital) offline preset adapter.

A ``.vital`` file is a JSON object with top-level metadata (``synth_version``,
``preset_name``, ``author``, ``comments``, ``preset_style``, ``macro1..4``) and
a ``settings`` dict holding every control as ``name: value`` plus nested
``modulations``, ``wavetables``, ``lfos`` and ``sample``. Structure confirmed
against Vital's ``LoadSave::stateToJson`` (src/common/load_save.cpp).

The adapter follows the design's Template Loader approach: start from a known
valid baseline patch so routing, wavetables, and untouched controls stay
valid, then mutate only the flat control keys we generate.
"""

from __future__ import annotations

import json
from pathlib import Path
from typing import Any

from . import vital_params

TEMPLATE_DIR = Path(__file__).resolve().parent.parent / "templates"
DEFAULT_TEMPLATE = TEMPLATE_DIR / "default.vital"


class VitalPreset:
    """A loaded Vital preset that can be mutated and serialized."""

    def __init__(self, data: dict[str, Any]):
        if "settings" not in data or not isinstance(data["settings"], dict):
            raise ValueError("not a valid .vital preset: missing 'settings' object")
        self.data = data

    # -- construction -----------------------------------------------------
    @classmethod
    def load(cls, path: str | Path) -> "VitalPreset":
        path = Path(path)
        data = json.loads(path.read_text(encoding="utf-8"))
        return cls(data)

    @classmethod
    def load_template(cls, path: str | Path | None = None) -> "VitalPreset":
        """Load the baseline template (the bundled default if none given)."""
        return cls.load(path or DEFAULT_TEMPLATE)

    # -- accessors --------------------------------------------------------
    @property
    def settings(self) -> dict[str, Any]:
        return self.data["settings"]

    def get(self, key: str, default: Any = None) -> Any:
        return self.settings.get(key, default)

    # -- mutation ---------------------------------------------------------
    def apply(self, values: dict[str, Any]) -> list[str]:
        """Write ``values`` into ``settings``, clamping to Vital's bounds.

        Returns a list of notes for any value that had to be clamped.
        Non-control keys (``modulations`` etc.) are written through as-is.
        """
        notes: list[str] = []
        for key, value in values.items():
            if key in {"modulations", "wavetables", "lfos", "sample"}:
                self.settings[key] = value
                continue
            clamped, was_clamped = vital_params.clamp(key, value)
            if was_clamped:
                notes.append(
                    f"clamped {key}: {value} -> {clamped} (Vital bounds)"
                )
            self.settings[key] = clamped
        return notes

    def set_metadata(
        self,
        preset_name: str | None = None,
        author: str | None = None,
        comments: str | None = None,
        preset_style: str | None = None,
    ) -> None:
        if preset_name is not None:
            self.data["preset_name"] = preset_name
        if author is not None:
            self.data["author"] = author
        if comments is not None:
            self.data["comments"] = comments
        if preset_style is not None:
            self.data["preset_style"] = preset_style

    # -- serialization ----------------------------------------------------
    def to_json(self) -> str:
        return json.dumps(self.data, indent=None, separators=(",", ":"))

    def save(self, path: str | Path) -> Path:
        path = Path(path)
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(self.to_json(), encoding="utf-8")
        return path
