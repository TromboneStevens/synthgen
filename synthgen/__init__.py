"""synthgen -- a category-aware synth preset randomizer for Vital.

Generates musically usable patches constrained to sound archetypes (Bass,
Lead, Kick, ...) by sampling bounded, category-specific distributions, applying
cross-parameter coupling rules, and clamping to the synth's legal ranges.
"""

from .engine import GenerationResult, generate, generate_batch
from .schema import Profile, load_profile, profile_from_dict

__version__ = "0.1.0"

__all__ = [
    "GenerationResult",
    "generate",
    "generate_batch",
    "Profile",
    "load_profile",
    "profile_from_dict",
    "__version__",
]
