"""Build a valid baseline default.vital template from a real Vital init preset.

The hand-built template (settings-only, empty wavetables/sample) was rejected by
Vital as "corrupted": Vital emits 3 real wavetable objects and a populated
`sample` object (keys: length/name/sample_rate/samples), and the hand-built one
had `wavetables: []` plus a `sample` with the wrong keys.

The reliable fix is to start from an actual Vital-emitted init patch
(vendored as scripts/vital_init_base.vital, a real init.vital fixture), which is
guaranteed loadable, and apply only our baseline voice tweaks:

  * osc 1 on, routed to filter 1 (osc_1_destination = 0 == "Filter 1")
  * filter 1 on

Everything else keeps Vital's genuine init defaults. Run from repo root:
    python scripts/build_template.py

Base preset vendored from a public Vital init fixture (Vital's .vital format is
open; the file contains no proprietary wavetable/sample design -- it is Vital's
own default init state). Content used for format compatibility only.
"""

from __future__ import annotations

import json
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BASE = Path(__file__).resolve().parent / "vital_init_base.vital"
TARGET = ROOT / "synthgen" / "templates" / "default.vital"


def main() -> None:
    preset = json.loads(BASE.read_text(encoding="utf-8"))
    s = preset["settings"]

    # Baseline voice: osc 1 on and routed to filter 1; filter 1 on.
    s["osc_1_on"] = 1.0
    s["osc_1_destination"] = 0.0  # 0 == Filter 1 (see strings::kDestinationNames)
    s["filter_1_on"] = 1.0

    # Metadata.
    preset["preset_name"] = "synthgen default"
    preset["author"] = "synthgen"
    preset["comments"] = "Baseline template for synthgen preset generation."
    preset["preset_style"] = ""

    TARGET.parent.mkdir(parents=True, exist_ok=True)
    TARGET.write_text(json.dumps(preset, separators=(",", ":")), encoding="utf-8")
    print(
        f"wrote {TARGET} ({TARGET.stat().st_size} bytes, "
        f"{len(s)} settings keys, synth_version {preset.get('synth_version')})"
    )


if __name__ == "__main__":
    main()
