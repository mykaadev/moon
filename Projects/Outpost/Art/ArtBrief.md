# Outpost: art brief

Outpost is the 3D sample of the Moon engine. It is a small working base on the Moon, seen at lunar dawn: the sun low on the horizon, long hard shadows, a black sky with the Earth hanging in it. It shows what the engine's 3D does: light in physical units, exposure that adapts going from the sunlit ground into a dark hangar, glowing lights, thousands of rocks, crates and boulders that fall and roll, and a world large enough that the Earth is drawn at its real distance.

## The look

- Real, worn, functional hardware, in the spirit of near-future space agency work: white and light gray panels, gold and silver foil, orange safety markings, dark solar cells, dusty bare metal.
- The ground is gray regolith: fine dust, small craters, scattered rocks. No color beyond warm-gray variation.
- Strong silhouettes that read under a single hard light. Bevel the edges that face the light, so they catch a highlight.
- Nothing copied from a real mission, film or game; designs are our own.

## Rules for every asset

- Made by a Python script run headless: `/mnt/shared/Apps/Linux/Blender/blender -b --factory-startup --python Art/Blender/<Name>.py`. The script builds the asset from nothing and exports it. Keep the script: it is the source of the asset.
- Exported as one `.glb` file to `Content/Meshes/<Name>.glb`, with images inside it (`export_format='GLB'`, `export_apply=True`, `export_image_format='AUTO'`), Y up as the exporter does by default.
- Real scale, in meters. The origin is at the bottom center, on the ground. The front faces Blender's -Y.
- Materials: Principled BSDF only. The engine reads the glTF metal-and-roughness material: base color, metallic and roughness (one image: roughness in green, metal in blue), a normal image with its strength, ambient occlusion, and emission (color times strength, with an optional image). Images are PNG or JPEG, up to 1024 px. It does not read vertex colors, a second UV map or texture transforms, and see-through materials draw as cut-outs (use Alpha through a Math Round node for a fence or leaves). Tick Backface Culling on closed shapes: the engine then skips their hidden faces.
- Glowing parts: an Emission color with a strength between 1 and 20.
- Every material bakes three images: base color, roughness and metal (green and blue), and a tangent-space normal map of its panel lines, crinkles and chips.
- Lamps that light the scene are Blender point or spot lights, exported as glTF lights in candela (`export_import_convert_lighting_mode='RAW'`).
- Collision is `COL_Box_<Name>` and `COL_Hull_<Name>` meshes beside the art, never drawn; a piece that moves on its own is a `PART_<Name>` node whose origin is the point it turns about.
- Simpler levels of detail are `<Node>_LOD1` and `_LOD2` nodes on the same images: every asset's finished mesh is reduced to a half and a quarter of its triangles, in `ExportCommon.py`. Each level is made two ways and keeps the one that strays least from the full mesh: collapsed whole, or each loose piece collapsed on its own as far as a shared deviation allows, so flat panels and shells give up triangles while thin rails, struts and frames keep their shape.
- Budgets: small props up to 2,000 triangles, vehicles and buildings up to 20,000, terrain up to 150,000. Rocks meant to be scattered by the thousands: 100 to 600 triangles each.
- Name meshes and materials clearly (`Habitat_Hull`, `M_FoilGold`).

## Assets

| Name | What | Team |
| --- | --- | --- |
| Habitat | A two-story cylindrical habitat module lying on its side on legs, windows that glow warm, a hatch | Structures |
| Hangar | A half-cylinder hangar with one open end, large enough for the rover, dark inside, a few lights inside | Structures |
| SolarArray | A row of tilted solar panels on a frame | Structures |
| CommsDish | A dish antenna on a mast with a base | Structures |
| LandingPad | A flat round pad with markings and edge lights | Structures |
| LightMast | A mast with a strong lamp head that glows | Structures |
| Rover | A six-wheeled open rover with seats, mesh wheels, an antenna | Vehicles |
| Lander | A small crewed lander on four legs, gold foil, a descent stage | Vehicles |
| Crate | A cargo crate about 1 m on each side, stencils in its image | Vehicles |
| FuelTank | A pressurized tank on a skid, about 2 m long | Vehicles |
| Terrain | 500 by 500 m of crater floor: two large craters and many small ones, gentle slopes, room for the base on a flat middle | Ground |
| Rock01 to Rock06 | Six rocks from fist-sized to knee-high, each different | Ground |
| Boulder01, Boulder02 | Two large boulders, 3 to 6 m | Ground |
| Earth | A sphere of radius 1 (the engine scales it to the real size) with an image of an Earth-like planet: our own continents, oceans and cloud swirls | Ground |

## What each team hands back

- The scripts in `Art/Blender/` and the files in `Content/Meshes/`.
- A line per asset in `Art/Assets-<Team>.md`: name, triangles, size in meters, materials.
- A preview render of each asset in `Art/Previews/<Name>.png`.
- A report in `Art/Reports/<Team>.md` on working with the engine's art pipeline: what was easy, what was missing, what had to be worked around, and what a real art team would need next.
