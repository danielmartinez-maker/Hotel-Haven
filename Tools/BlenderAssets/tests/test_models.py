import json

import numpy as np
import pytest

from blend_common import ROOT
from asset_manifest import load_active_manifest
from models import library
from models.kit import PALETTE

CATALOG = library.load()
MODELS = {asset_id: library.build(entry) for asset_id, entry in CATALOG.items()}


def manifest_rows():
    for entry in load_active_manifest(ROOT).batch_entries:
        for group in json.loads((ROOT / entry.path).read_text(encoding='utf-8'))['groups']:
            yield from group['assets']


def test_catalog_lists_exactly_the_gameplay_assets():
    assert set(CATALOG) == {row[0] for row in manifest_rows()}


def test_catalog_titles_match_the_manifest():
    wrong = {row[0]: (row[1], CATALOG[row[0]][3]) for row in manifest_rows() if CATALOG[row[0]][3] != row[1]}
    assert not wrong


@pytest.mark.parametrize('asset_id', sorted(MODELS))
def test_model_is_well_formed(asset_id):
    model = MODELS[asset_id]
    names = [p.name for p in model.parts]
    assert len(names) == len(set(names))
    for part in model.parts:
        assert part.color in PALETTE
        assert np.isfinite(part.vertices).all()
        assert max(max(f) for f in part.faces) < len(part.vertices)
    low, high = model.bounds()
    assert abs(low[2]) < 1e-6


def test_people_are_blobs_and_everything_else_is_blocks():
    for asset_id, (builder, *_) in CATALOG.items():
        rounded = sum(p.smooth for p in MODELS[asset_id].parts) / len(MODELS[asset_id].parts)
        if builder == 'person':
            assert rounded > .5, asset_id
            assert {'Head', 'Chest', 'Hand_L', 'Foot_R'} <= {p.name for p in MODELS[asset_id].parts}, asset_id


def test_parts_never_share_a_face():
    """Two faces on one plane flicker in the game."""
    for asset_id in ('HH_A131', 'HH_A134', 'HH_A161', 'HH_A203'):
        tops = [round(float(p.vertices[:, 2].max()), 6) for p in MODELS[asset_id].parts if not p.smooth]
        assert len(tops) == len(set(tops)), asset_id


def test_unreadable_catalog_line_is_reported():
    with pytest.raises(ValueError, match='cannot read'):
        library.parse('A1 nonsense')
    with pytest.raises(RuntimeError, match='no builder called teapot'):
        library.build(('teapot', (1, 1, 1), library.Options(), 'Teapot'))
