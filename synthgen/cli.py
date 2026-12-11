"""Command-line interface for synthgen.

    synthgen generate <category> [options]
    synthgen list

Examples::

    synthgen generate bass -n 25 -o out/
    synthgen generate lead --seed 42 --report
    synthgen generate kick --profile ./my_kick.json
"""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

from .engine import generate_batch
from .schema import ProfileError, load_profile

BUILTIN_PROFILE_DIR = Path(__file__).resolve().parent / "profiles"


def _resolve_profile_path(category: str, explicit: str | None) -> Path:
    if explicit:
        return Path(explicit)
    candidate = BUILTIN_PROFILE_DIR / f"{category.lower()}.json"
    if not candidate.exists():
        raise ProfileError(
            f"no built-in profile '{category}'. "
            f"Available: {', '.join(_builtin_names())}"
        )
    return candidate


def _builtin_names() -> list[str]:
    return sorted(p.stem for p in BUILTIN_PROFILE_DIR.glob("*.json"))


def _slugify(name: str) -> str:
    return "".join(c if c.isalnum() else "_" for c in name).strip("_").lower()


def cmd_generate(args: argparse.Namespace) -> int:
    try:
        profile_path = _resolve_profile_path(args.category, args.profile)
        profile = load_profile(profile_path)
    except ProfileError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 2

    out_dir = Path(args.output)
    results = generate_batch(
        profile,
        count=args.count,
        seed=args.seed,
        template_path=args.template,
        author=args.author,
    )

    written = []
    for result in results:
        filename = f"{_slugify(profile.name)}_{result.seed}.vital"
        path = out_dir / profile.name / filename
        result.preset.save(path)
        written.append(path)
        if args.report:
            print(f"\n=== {path} ===")
            print(result.report())

    print(
        f"\nGenerated {len(written)} '{profile.name}' preset(s) "
        f"in {out_dir / profile.name}/"
    )
    for p in written:
        print(f"  {p}")
    print(
        "\nNote: guardrails guarantee parameter sanity (legal ranges, sane "
        "couplings), not audio loudness/silence. Audition in Vital before use."
    )
    return 0


def cmd_list(args: argparse.Namespace) -> int:
    print("Built-in profiles:")
    for name in _builtin_names():
        try:
            profile = load_profile(BUILTIN_PROFILE_DIR / f"{name}.json")
            print(f"  {name:<8} {profile.description}")
        except ProfileError as exc:
            print(f"  {name:<8} (invalid: {exc})")
    return 0


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(
        prog="synthgen",
        description="Category-aware Vital preset randomizer.",
    )
    sub = parser.add_subparsers(dest="command", required=True)

    gen = sub.add_parser("generate", help="generate one or more presets")
    gen.add_argument("category", help="built-in category name (e.g. bass, lead, kick)")
    gen.add_argument("-n", "--count", type=int, default=1, help="number of presets")
    gen.add_argument("-o", "--output", default="out", help="output directory")
    gen.add_argument("--seed", type=int, default=None, help="batch seed for reproducibility")
    gen.add_argument("--profile", default=None, help="path to a custom profile JSON")
    gen.add_argument("--template", default=None, help="path to a baseline .vital template")
    gen.add_argument("--author", default="synthgen", help="preset author metadata")
    gen.add_argument("--report", action="store_true", help="print a per-preset report")
    gen.set_defaults(func=cmd_generate)

    lst = sub.add_parser("list", help="list built-in profiles")
    lst.set_defaults(func=cmd_list)

    return parser


def main(argv: list[str] | None = None) -> int:
    parser = build_parser()
    args = parser.parse_args(argv)
    return args.func(args)


if __name__ == "__main__":
    raise SystemExit(main())
