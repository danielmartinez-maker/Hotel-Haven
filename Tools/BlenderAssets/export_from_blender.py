"""Export every asset in the .blend library to the game's GLB format.

Run after generate_all_assets.py, which supplies the gameplay metadata. Shape,
colour and shading then come from Blender, with all modifiers applied.
"""
from __future__ import annotations

import argparse
import json
from pathlib import Path

import bpy
import numpy as np
import trimesh

from blend_common import (asset_collections, blend_path, material_name, part_name)
from asset_manifest import load_active_manifest
from quality_enrichment import enrich_asset_sidecar


def exported_material(material):
    if material is None:
        raise ValueError('a part has no material')
    shader = next((n for n in material.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None)
    if shader is None:
        raise ValueError(f'material {material.name} has no Principled BSDF')
    if shader.inputs['Base Color'].is_linked:
        raise ValueError(f'material {material.name} uses a texture; the game supports plain colours only')
    color = [*shader.inputs['Base Color'].default_value[:3], shader.inputs['Alpha'].default_value]
    return trimesh.visual.material.PBRMaterial(
        name=material_name(material.name),
        baseColorFactor=np.clip(np.rint(np.array(color) * 255), 0, 255).astype(np.uint8),
        metallicFactor=round(float(shader.inputs['Metallic'].default_value), 4),
        roughnessFactor=round(float(shader.inputs['Roughness'].default_value), 4),
        doubleSided=False,
    )


def triangles_by_material(obj, depsgraph):
    """Yield (material, vertices, normals, faces) with modifiers applied."""
    evaluated = obj.evaluated_get(depsgraph)
    mesh = evaluated.to_mesh()
    try:
        mesh.calc_loop_triangles()
        count = len(mesh.loop_triangles)
        if not count:
            return
        points = np.empty(len(mesh.vertices) * 3)
        mesh.vertices.foreach_get('co', points)
        corner_vertex = np.empty(len(mesh.loops), dtype=np.int64)
        mesh.loops.foreach_get('vertex_index', corner_vertex)
        normals = np.empty(len(mesh.loops) * 3)
        mesh.corner_normals.foreach_get('vector', normals)
        corners = np.empty(count * 3, dtype=np.int64)
        mesh.loop_triangles.foreach_get('loops', corners)
        slots = np.empty(count, dtype=np.int64)
        mesh.loop_triangles.foreach_get('material_index', slots)
        corner_data = np.hstack((points.reshape(-1, 3)[corner_vertex], normals.reshape(-1, 3))).round(6)
        corners = corners.reshape(-1, 3)
        for slot in np.unique(slots):
            used = corner_data[corners[slots == slot]]
            # A bevel as wide as its block leaves triangles with no area.
            a, b, c = (used[:, k, :3] for k in range(3))
            used = used[np.linalg.norm(np.cross(b - a, c - a), axis=1) > 4e-10].reshape(-1, 6)
            if not len(used):
                continue
            unique, index = np.unique(used, axis=0, return_inverse=True)
            yield (evaluated.material_slots[slot].material if len(evaluated.material_slots) else None,
                   unique[:, :3], unique[:, 3:], index.reshape(-1, 3))
    finally:
        evaluated.to_mesh_clear()


def asset_scene(collection, depsgraph) -> trimesh.Scene:
    asset_id = collection.name
    root = collection.objects.get(asset_id)
    if root is None or root.type != 'EMPTY':
        raise ValueError('its root empty is missing')
    meshes = {o for o in collection.all_objects if o.type == 'MESH' and not o.hide_render}
    if not meshes:
        raise ValueError('it has no visible mesh')
    scene = trimesh.Scene()
    names = {}

    def visit(obj):
        if obj in names:
            return
        parent = obj.parent if obj.parent in meshes else None
        if parent is not None:
            visit(parent)
        anchor = parent or root
        matrix = np.array(anchor.matrix_world.inverted_safe() @ obj.matrix_world).round(6)
        if np.linalg.det(matrix[:3, :3]) <= 0:
            raise ValueError(f'{obj.name} is mirrored or flat; apply its scale in Blender')
        name = part_name(asset_id, obj.name)
        first = True
        for material, vertices, normals, faces in triangles_by_material(obj, depsgraph):
            geometry = trimesh.Trimesh(vertices, faces, vertex_normals=normals, process=False)
            geometry.visual = trimesh.visual.TextureVisuals(material=exported_material(material))
            # Extra materials ride along as children so names stay stable.
            node = name if first else f'{name}_{material_name(material.name)}'
            scene.add_geometry(
                geometry, node_name=node, geom_name=node,
                parent_node_name=(names[parent] if parent else None) if first else name,
                transform=matrix if first else None)
            first = False
        if first:
            raise ValueError(f'{obj.name} has no faces')
        names[obj] = name

    for obj in sorted(meshes, key=lambda o: o.name):
        visit(obj)
    return scene


def export_batch(root: Path, entry) -> int:
    source = blend_path(root, entry.batch)
    if not source.is_file():
        raise RuntimeError(f'missing Blender source {source}')
    bpy.ops.wm.open_mainfile(filepath=str(source), load_ui=False)
    exports = root / 'Art' / 'Exports' / f'Batch{entry.batch:02d}'
    rows = {}
    for group in json.loads((root / entry.path).read_text(encoding='utf-8'))['groups']:
        for row in group['assets']:
            rows[row[0]] = {'profile': row[4], 'family': str(group['family']), 'material_family': row[3]}
    found = asset_collections(bpy)
    if set(found) != set(rows):
        raise RuntimeError(f'{source.name}: missing {sorted(set(rows) - set(found))}, '
                           f'not in the manifest {sorted(set(found) - set(rows))}')
    depsgraph = bpy.context.evaluated_depsgraph_get()
    relative = source.relative_to(root).as_posix()
    for asset_id, collection in sorted(found.items()):
        glb = exports / f'{asset_id}.glb'
        sidecar = glb.with_name(glb.name + '.asset.json')
        if not sidecar.is_file():
            raise RuntimeError(f'{asset_id}: run generate_all_assets.py first')
        try:
            scene = asset_scene(collection, depsgraph)
        except ValueError as error:
            raise RuntimeError(f'{source.name}: {asset_id}: {error}') from error
        glb.write_bytes(trimesh.exchange.gltf.export_glb(scene, include_normals=True))
        data = json.loads(sidecar.read_text(encoding='utf-8'))
        data['source'] = relative
        data['authoring_provenance'] = {'provider': 'blender', 'source': relative}
        sidecar.write_text(json.dumps(data, indent=2, sort_keys=True) + '\n', encoding='utf-8')
        enrich_asset_sidecar(glb, sidecar, rows[asset_id])
    return len(found)


def export_all(root: Path, batches=None) -> int:
    root = Path(root).resolve()
    return sum(export_batch(root, entry) for entry in load_active_manifest(root).batch_entries
               if not batches or entry.batch in batches)


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('repo_root', nargs='?', default='.')
    parser.add_argument('--batch', type=int, action='append', help='only these batches')
    args = parser.parse_args()
    print(f'exported {export_all(Path(args.repo_root), args.batch)} assets from Blender')


if __name__ == '__main__':
    main()
