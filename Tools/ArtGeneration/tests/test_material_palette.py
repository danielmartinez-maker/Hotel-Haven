import importlib
import json
import re
import sys
from pathlib import Path

import pytest

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT))

OWNERS = ('batch01_generate', 'batch02_generate', 'batch03_generate', 'batch04_generate',
          'batch05_generate', 'service_asset_factory', 'v2_asset_common')


def manifest_families():
    folder = ROOT.parents[1] / 'GameData' / 'AssetDefinitions' / 'Manifest'
    return {row[3] for path in folder.glob('asset_batch_*.json')
            for group in json.loads(path.read_text())['groups'] for row in group['assets']}


@pytest.mark.parametrize('owner', OWNERS)
def test_vegetation_is_green(owner):
    red, green, blue, _ = importlib.import_module(owner).PALETTE['MAT_VEGETATION'][0]
    assert green > red * 1.3 and green > blue * 1.3


@pytest.mark.parametrize('owner', OWNERS)
def test_no_shared_family_is_missing(owner):
    from material_palette import SHARED_PALETTE
    assert set(SHARED_PALETTE) <= set(importlib.import_module(owner).PALETTE)


def test_every_family_named_by_a_generator_has_a_colour():
    known = set()
    for owner in OWNERS:
        known |= set(importlib.import_module(owner).PALETTE)
    named = set()
    for path in ROOT.glob('*.py'):
        named |= set(re.findall(r"'(MAT_[A-Z_]+[A-Z])'", path.read_text()))
    # Character composites colour each body part themselves.
    missing = (named | manifest_families()) - known
    assert not missing, sorted(missing)
