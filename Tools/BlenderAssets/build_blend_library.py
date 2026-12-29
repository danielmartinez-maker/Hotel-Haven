"""Model the Hotel Haven library in Blender, one .blend file per batch.

models/catalog.txt says what each asset is; this turns it into Blender objects
with live bevels, shared materials and Asset Browser previews. The .blend files
are what the game is exported from, so an existing file is only replaced with
--force, which discards edits made in Blender.
"""
from __future__ import annotations

import argparse
import json
import math
import tempfile
import uuid
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

from blend_common import SOFT_EDGES, blend_dir, blend_path, object_name
from asset_manifest import load_active_manifest
from models import library
from models.kit import PALETTE

COLUMNS = 10
GAP = 1.0


def catalog_id(family: str) -> str:
    return str(uuid.uuid5(uuid.NAMESPACE_URL, 'hotel-haven/asset-family/' + family))


def write_catalogs(root: Path, families) -> None:
    lines = ['# Asset catalogs for the Hotel Haven Blender library.', '', 'VERSION 1', '']
    for family in sorted(families):
        title = family.replace('_', ' ').capitalize()
        lines.append(f'{catalog_id(family)}:Hotel Haven/{title}:{title}')
    (blend_dir(root) / 'blender_assets.cats.txt').write_text('\n'.join(lines) + '\n', encoding='utf-8')


def linear(code: str):
    """An sRGB hex colour as the linear values Blender and glTF use."""
    channels = (int(code[i:i + 2], 16) / 255 for i in (0, 2, 4))
    return tuple(c / 12.92 if c <= .04045 else ((c + .055) / 1.055) ** 2.4 for c in channels)


def material_for(color: str, cache: dict):
    if color in cache:
        return cache[color]
    code, alpha, metallic, roughness = PALETTE[color]
    material = bpy.data.materials.new('MAT_' + color.upper())
    if material.node_tree is None:
        material.use_nodes = True
    shader = next(n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED')
    shader.inputs['Base Color'].default_value = (*linear(code), 1.0)
    shader.inputs['Alpha'].default_value = alpha
    shader.inputs['Metallic'].default_value = metallic
    shader.inputs['Roughness'].default_value = roughness
    material.diffuse_color = (*linear(code), alpha)
    if alpha < 0.999:
        material.surface_render_method = 'BLENDED'
    cache[color] = material
    return material


def add_part(collection, root, asset_id: str, part, materials: dict):
    name = object_name(asset_id, part.name)
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata((part.vertices - part.origin).tolist(), [], part.faces)
    mesh.materials.append(material_for(part.color, materials))
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    obj.parent = root
    obj.location = part.origin
    if part.smooth:
        mesh.shade_smooth()
    if part.soft:
        # Live, so the edge can be made softer or sharper in Blender.
        mesh.shade_smooth()
        bevel = obj.modifiers.new(SOFT_EDGES, 'BEVEL')
        bevel.width = part.soft
        bevel.segments = 1
        bevel.limit_method = 'ANGLE'
        bevel.angle_limit = math.radians(50)
        bevel.harden_normals = True
    return obj


def add_asset(scene, asset_id: str, row, family: str, model, materials: dict):
    collection = bpy.data.collections.new(asset_id)
    scene.collection.children.link(collection)
    root = bpy.data.objects.new(asset_id, None)
    root.empty_display_size = 0.15
    root.show_name = True
    collection.objects.link(root)
    for part in model.parts:
        add_part(collection, root, asset_id, part, materials)

    collection.asset_mark()
    data = collection.asset_data
    data.catalog_id = catalog_id(family)
    data.description = row[1]
    for tag in (row[1], row[2], family):
        data.tags.new(tag, skip_if_exists=True)
    return collection, root, np.array(model.bounds())


def lay_out(items) -> None:
    """Stand the assets in rows with room to walk between them."""
    y = 0.0
    for start in range(0, len(items), COLUMNS):
        line = items[start:start + COLUMNS]
        x = 0.0
        depth = max(b[1][1] - b[0][1] for _, _, b in line)
        for collection, root, bounds in line:
            root.location = (x - bounds[0][0], y - bounds[1][1], 0.0)
            # Keeps the asset under the cursor when dropped into a scene.
            collection.instance_offset = root.location
            x += bounds[1][0] - bounds[0][0] + GAP
        y -= depth + GAP


def prepare_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = 'METRIC'
    scene.view_settings.view_transform = 'Standard'
    world = bpy.data.worlds.new('Studio')
    if world.node_tree is None:
        world.use_nodes = True
    background = next(n for n in world.node_tree.nodes if n.type == 'BACKGROUND')
    background.inputs['Color'].default_value = (.80, .87, 1.0, 1)
    background.inputs['Strength'].default_value = .75
    scene.world = world
    light = bpy.data.lights.new('Sun', 'SUN')
    light.energy = 3.0
    light.angle = math.radians(6)
    light.color = (1.0, .94, .84)
    sun = bpy.data.objects.new('Sun', light)
    sun.rotation_euler = (math.radians(48), math.radians(8), math.radians(35))
    scene.collection.objects.link(sun)
    camera = bpy.data.objects.new('Camera', bpy.data.cameras.new('Camera'))
    camera.data.type = 'ORTHO'
    camera.rotation_euler = (math.radians(60), 0, math.radians(40))
    scene.collection.objects.link(camera)
    scene.camera = camera
    return scene


def frame(scene, low, high, margin=1.12) -> None:
    camera = scene.camera
    rotation = camera.rotation_euler.to_matrix()
    corners = [Vector((x, y, z)) for x in (low[0], high[0])
               for y in (low[1], high[1]) for z in (low[2], high[2])]
    local = [rotation.transposed() @ c for c in corners]
    span = [(min(c[i] for c in local), max(c[i] for c in local)) for i in range(3)]
    camera.data.ortho_scale = margin * max(span[0][1] - span[0][0], span[1][1] - span[1][0])
    middle = Vector((sum(span[0]) / 2, sum(span[1]) / 2, span[2][1] + 10))
    camera.location = rotation @ middle
    camera.data.clip_end = 200


def add_thumbnails(scene, items, size=128) -> None:
    """Render each asset alone for the Asset Browser."""
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 12
    scene.cycles.use_denoising = False
    scene.render.resolution_x = scene.render.resolution_y = size
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    for collection, _, _ in items:
        collection.hide_render = True
    with tempfile.TemporaryDirectory() as folder:
        for collection, root, bounds in items:
            collection.hide_render = False
            offset = np.array(root.location)
            frame(scene, bounds[0] + offset, bounds[1] + offset)
            scene.render.filepath = str(Path(folder) / f'{collection.name}.png')
            bpy.ops.render.render(write_still=True)
            with bpy.context.temp_override(id=collection):
                bpy.ops.ed.lib_id_load_custom_preview(filepath=scene.render.filepath)
            collection.hide_render = True
    for collection, _, _ in items:
        collection.hide_render = False


def build_batch(root: Path, entry, thumbnails: bool = True) -> Path:
    data = json.loads((root / entry.path).read_text(encoding='utf-8'))
    models = library.load()
    scene = prepare_scene()
    materials: dict = {}
    items = []
    for group in data['groups']:
        for row in group['assets']:
            items.append(add_asset(scene, row[0], row, str(group['family']),
                                   library.build(models[row[0]]), materials))
    lay_out(items)
    bpy.context.view_layer.update()
    if thumbnails:
        add_thumbnails(scene, items)
    low = np.min([b[0] + np.array(r.location) for _, r, b in items], axis=0)
    high = np.max([b[1] + np.array(r.location) for _, r, b in items], axis=0)
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    scene.render.film_transparent = False
    scene.render.filepath = '//'
    scene.cycles.samples = 64
    frame(scene, low, high)
    path = blend_path(root, entry.batch)
    path.parent.mkdir(parents=True, exist_ok=True)
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(path), compress=True)
    return path


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('repo_root', nargs='?', default='.')
    parser.add_argument('--batch', type=int, action='append', help='only these batches')
    parser.add_argument('--force', action='store_true', help='replace files, losing Blender edits')
    parser.add_argument('--no-thumbnails', action='store_true')
    args = parser.parse_args()
    root = Path(args.repo_root).resolve()
    manifest = load_active_manifest(root)
    blend_dir(root).mkdir(parents=True, exist_ok=True)
    write_catalogs(root, {family for family, _, _ in manifest.iter_rows()})
    for entry in manifest.batch_entries:
        if args.batch and entry.batch not in args.batch:
            continue
        if blend_path(root, entry.batch).exists() and not args.force:
            print(f'kept {blend_path(root, entry.batch).name}: already exists')
            continue
        path = build_batch(root, entry, not args.no_thumbnails)
        print(f'built {path.name}: {path.stat().st_size // 1024} KB')


if __name__ == '__main__':
    main()
