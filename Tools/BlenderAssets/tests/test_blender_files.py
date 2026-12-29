import bpy
import numpy as np
import pytest
import trimesh

import build_blend_library as builder
from blend_common import ROOT, asset_collections, blend_path, material_name, part_name
from asset_manifest import load_active_manifest
from export_from_blender import asset_scene, exported_material
from models.kit import Model


@pytest.fixture
def scene():
    return builder.prepare_scene()


def add(scene, build):
    model = Model()
    build(model)
    model.finish()
    row = ['HH_A999', 'Test Asset', 'test']
    collection, _, _ = builder.add_asset(scene, 'HH_A999', row, 'lobby', model, {})
    bpy.context.view_layer.update()
    return collection


def test_every_batch_has_a_blender_file_with_all_its_assets():
    manifest = load_active_manifest(ROOT)
    expected = {}
    for entry in manifest.batch_entries:
        path = blend_path(ROOT, entry.batch)
        assert path.is_file(), path
        with bpy.data.libraries.load(str(path)) as (source, _):
            expected[entry.batch] = [c for c in source.collections if c.startswith('HH_A')]
    listed = [asset_id for ids in expected.values() for asset_id in ids]
    assert len(listed) == len(set(listed)) == sum(1 for _ in manifest.iter_rows())


def test_export_keeps_names_size_colour_and_bevels(scene):
    collection = add(scene, lambda m: m.box('Seat', 0, 0, 0, 1.0, .5, .4, 'teal'))
    exported = asset_scene(collection, bpy.context.evaluated_depsgraph_get())
    glb = trimesh.load(trimesh.util.wrap_as_stream(exported.export(file_type='glb')), file_type='glb')
    assert np.allclose(glb.extents, (1.0, .5, .4), atol=.01)
    assert 'Seat' in glb.graph.nodes_geometry
    mesh = next(iter(glb.geometry.values()))
    assert len(mesh.faces) > 12
    red, green, blue = mesh.visual.material.baseColorFactor[:3]
    assert green > blue > red


def test_export_drops_triangles_with_no_area(scene):
    collection = add(scene, lambda m: m.box('Chip', 0, 0, 0, .3, .3, .012, 'gold', soft=.02))
    exported = asset_scene(collection, bpy.context.evaluated_depsgraph_get())
    for mesh in exported.geometry.values():
        assert (mesh.area_faces > 1e-10).all()


def test_textured_materials_are_refused(scene):
    collection = add(scene, lambda m: m.box('Seat', 0, 0, 0, 1, 1, 1, 'teal'))
    material = next(o for o in collection.objects if o.type == 'MESH').data.materials[0]
    shader = next(n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    image = material.node_tree.nodes.new('ShaderNodeTexImage')
    material.node_tree.links.new(image.outputs['Color'], shader.inputs['Base Color'])
    with pytest.raises(ValueError, match='texture'):
        exported_material(material)


def test_names_survive_blender_suffixes():
    assert material_name('MAT_TEAL.001') == 'MAT_TEAL'
    assert part_name('HH_A001', 'HH_A001/Body') == 'Body'
    assert part_name('HH_A001', 'New part') == 'New part'


def test_asset_collections_ignore_other_collections(scene):
    add(scene, lambda m: m.box('Seat', 0, 0, 0, 1, 1, 1, 'teal'))
    bpy.data.collections.new('Notes')
    assert set(asset_collections(bpy)) == {'HH_A999'}
