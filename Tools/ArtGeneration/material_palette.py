"""Colours for material families, shared by every asset generator.

Generators keep their own tuned values; a family one of them leaves out is
taken from here, so nothing silently falls back to an unrelated colour.
Values are linear light, as glTF expects.
"""

SHARED_PALETTE = {
    'MAT_BLACKENED_STEEL': ((0.10, 0.12, 0.13, 1.0), 0.78, 0.50),
    'MAT_BRASS_BRUSHED': ((0.58, 0.38, 0.13, 1.0), 0.80, 0.46),
    'MAT_BRASS_POLISHED': ((0.62, 0.38, 0.10, 1.0), 0.88, 0.30),
    'MAT_CERAMIC_FIXTURE': ((0.76, 0.75, 0.70, 1.0), 0.0, 0.30),
    'MAT_EMISSIVE_WARM': ((0.92, 0.64, 0.30, 1.0), 0.0, 0.34),
    'MAT_GLASS_CLEAR': ((0.34, 0.55, 0.64, 0.42), 0.0, 0.10),
    'MAT_LINEN': ((0.88, 0.86, 0.80, 1.0), 0.0, 0.88),
    'MAT_PAVING': ((0.42, 0.41, 0.39, 1.0), 0.0, 0.76),
    'MAT_PLASTER_WARM': ((0.72, 0.66, 0.56, 1.0), 0.0, 0.80),
    'MAT_SIGNAGE': ((0.16, 0.17, 0.17, 1.0), 0.25, 0.44),
    'MAT_STAINLESS': ((0.58, 0.61, 0.62, 1.0), 0.85, 0.42),
    'MAT_STONE_LIGHT': ((0.58, 0.55, 0.50, 1.0), 0.0, 0.72),
    'MAT_UPHOLSTERY': ((0.42, 0.31, 0.25, 1.0), 0.0, 0.84),
    'MAT_VEGETATION': ((0.11, 0.29, 0.08, 1.0), 0.0, 0.80),
    'MAT_WOOD_WARM': ((0.42, 0.22, 0.10, 1.0), 0.0, 0.52),
}


def with_shared(palette: dict) -> dict:
    """The generator's own palette, with missing families filled in."""
    return {**SHARED_PALETTE, **palette}
