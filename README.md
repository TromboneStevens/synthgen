# synthgen

A modular, **category-aware preset randomizer** for the [Vital](https://vital.audio) wavetable synthesizer. Instead of uniformly randomizing every parameter (which almost always yields silence or harsh noise), synthgen samples **bounded, category-specific distributions**, applies cross-parameter **coupling rules**, and clamps everything to Vital's legal ranges — producing novel patches that are actually playable for a chosen archetype (**Bass**, **Lead**, **Kick**).

## Why this is not just `random()`

- **Perceptual sampling.** Frequencies and envelope times use log-uniform sampling so sweeps feel even across the audible range rather than bunched at the top. Sweet-spot parameters (detune) use clamped Gaussians.
- **Correct units.** Vital stores filter cutoff as MIDI semitones (`[8, 136]`) and envelope times on a quartic curve (`seconds = stored⁴`). synthgen samples in **Hz and milliseconds** and converts, so a profile that says "60–800 Hz" means exactly that. See [`synthgen/units.py`](synthgen/units.py).
- **Coupling rules** (the "smart" layer): resonance↔drive guardrail, percussive pitch-envelope blip, bass sub-oscillator phase integrity, and modulation-depth scaling. See [`synthgen/coupling.py`](synthgen/coupling.py).
- **Template-based.** Every patch starts from a known-valid baseline `.vital`, so routing, wavetables, and untouched controls stay valid.

## Install

```bash
pip install -e ".[dev]"
```

Requires Python 3.10+. No runtime dependencies (standard library only).

## Usage

```bash
# list built-in categories
python -m synthgen.cli list

# generate one bass patch with a report of every decision
python -m synthgen.cli generate bass --seed 42 --report

# batch of 25 leads into ./out/Lead/
python -m synthgen.cli generate lead -n 25 -o out

# use your own profile / baseline template
python -m synthgen.cli generate kick --profile ./my_kick.json --template ./base.vital
```

(After `pip install`, the `synthgen` console script is also available.)

Generated files land in `<output>/<Category>/<category>_<seed>.vital`. Load them in Vital via **File → Load Preset**, or drop them into your Vital user preset folder.

### As a library

```python
from synthgen import load_profile, generate

profile = load_profile("synthgen/profiles/bass.json")
result = generate(profile, seed=42)
result.preset.save("my_bass.vital")
print(result.report())   # sampled values, coupling notes, any safety clamps
```

## How it works — the four-stage pipeline

```
[Category Profile] → [Template Loader] → [Bounded & Coupled Sampler] → [Safety & Export]
```

1. **Template Loader** ([`adapters/vital.py`](synthgen/adapters/vital.py)) — loads the baseline [`default.vital`](synthgen/templates/) so unrandomized parameters keep a valid signal path.
2. **Category Rule Engine** ([`schema.py`](synthgen/schema.py)) — a declarative JSON profile names each Vital key, a distribution, a human range, and a unit.
3. **Coupling Resolver** ([`coupling.py`](synthgen/coupling.py)) — runs after sampling to fix conflicting states.
4. **Safety Clamp & Serializer** ([`adapters/vital_params.py`](synthgen/adapters/vital_params.py)) — clamps every value to Vital's documented hard bounds, then writes JSON.

## Profiles

A profile is plain JSON. Each rule:

```json
{ "key": "filter_1_cutoff", "dist": "log_uniform", "unit": "cutoff_hz", "low": 60, "high": 800 }
```

- `dist`: `uniform` | `log_uniform` | `normal` | `categorical` | `fixed`
- `unit`: `raw` (store as-is) | `cutoff_hz` | `env_ms` | `env_seconds`
- `coupling`: list of rule names to apply after sampling

Copy [`synthgen/profiles/bass.json`](synthgen/profiles/bass.json) as a starting point and pass it with `--profile`.

## Scope and honest limits

The guardrails guarantee **parameter sanity** — legal ranges and sane cross-parameter couplings. They do **not** guarantee **audio safety** (true peak level, silence detection); that requires rendering audio through the synth, which is out of scope for this offline MVP. Always audition generated patches in Vital. A real-time audio-check adapter is a natural next step (design §5, Phase 2).

## Development

```bash
python -m pytest -q
python scripts/build_template.py   # regenerate the baseline template
```

## Attribution

Vital parameter names, ranges, and the `.vital` JSON structure were transcribed from the [Vital source](https://github.com/mtytel/vital) (`src/common/synth_parameters.cpp`, `load_save.cpp`), which is GPL-3.0. synthgen reads and writes Vital's open preset format; it bundles no Vital code or wavetable data. Content was transcribed/paraphrased for compliance with licensing restrictions.

## License

MIT (see [`pyproject.toml`](pyproject.toml)). Note that the `.vital` format it targets originates from a GPL-3.0 project; this tool only produces data files for it.
