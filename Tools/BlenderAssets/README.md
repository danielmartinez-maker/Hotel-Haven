# Hotel Haven models in Blender

The game's 800 models live in `Art/Source/Blender/Batch01.blend` to
`Batch16.blend`, 50 to a file. People are soft low-poly blobs; everything else
is made of chunky blocks with softened edges.

## Change a model by hand

1. Open its batch file in Blender 5.3 or newer. Each model is a collection
   named by its id, such as `HH_A113`, and shows up with a preview in the Asset
   Browser.
2. Edit it. Parts are ordinary objects parented to the model's empty. Edges are
   softened by a live **Soft edges** bevel. The front faces -Y and the model
   stands on the ground; one unit is one metre.
3. Save, then export:

   ```
   pip install -r Tools/BlenderAssets/requirements.txt
   python Tools/ArtGeneration/generate_all_assets.py .
   python Tools/BlenderAssets/export_from_blender.py .
   python Tools/ArtGeneration/validate_generated_geometry.py .
   ```

Use plain colours (Principled BSDF base colour and alpha). The game has no
textures, and the exporter says so if it finds one. Keep part names that start
with `MOV_`, and the body part names of people: gameplay looks for them.

## Rebuild from the catalog

`models/catalog.txt` has one line per model: size, kind and colours. After
changing it:

```
python Tools/BlenderAssets/build_blend_library.py . --batch 3 --force
```

`--force` replaces the file, **including anything edited by hand in it**.

## Not included

People have separate body parts but no Blender armature. Their animation data
still comes from `Tools/ArtGeneration`, and the game moves them as whole
figures.
