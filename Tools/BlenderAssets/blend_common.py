"""Shared rules for moving Hotel Haven assets in and out of Blender.

One .blend file holds one manifest batch. Every asset is a collection named by
its asset id, marked for Blender's Asset Browser, with a root empty of the same
name. Parts are parented to that root and named "<asset id>/<part name>".
Files use metres with Z up, exactly like the exported GLBs.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
ART_TOOLS = ROOT / 'Tools' / 'ArtGeneration'
if str(ART_TOOLS) not in sys.path:
    sys.path.insert(0, str(ART_TOOLS))

ASSET_ID = re.compile(r'^HH_A\d{3,}$')
MATERIAL_NAME = re.compile(r'^MAT_[A-Z0-9_]+')
SOFT_EDGES = 'Soft edges'


def blend_dir(root: Path) -> Path:
    return Path(root) / 'Art' / 'Source' / 'Blender'


def blend_path(root: Path, batch: int) -> Path:
    return blend_dir(root) / f'Batch{batch:02d}.blend'


def object_name(asset_id: str, part: str) -> str:
    return f'{asset_id}/{part}'


def part_name(asset_id: str, name: str) -> str:
    """Part name for an object, including ones an artist added or renamed."""
    prefix = asset_id + '/'
    return name[len(prefix):] if name.startswith(prefix) else name


def material_name(name: str) -> str:
    """Drop the colour suffix and Blender's .001 from a material name."""
    match = MATERIAL_NAME.match(name)
    return match.group(0).rstrip('_') if match else name


def asset_collections(bpy) -> dict:
    return {c.name: c for c in bpy.data.collections if ASSET_ID.match(c.name)}
