# Outpost rebuilt: what the engine showed

Roadmap row R.29 rebuilt Outpost on the reviews' work: full materials, levels of detail, collision and moving parts from the art, lamps from glTF light nodes. This page lists what the rebuild found in the engine, good and bad. Nothing in it is decided.

## What was rebuilt

| Part | Now |
| --- | --- |
| Materials | the six structures bake base color, roughness and metal, and normal images; vehicles, props and rocks still bake base color only |
| Levels of detail | every mesh but the Earth has `_LOD1` and `_LOD2`, its finished mesh collapsed to a half and a quarter of its triangles |
| Collision | every structure, vehicle and prop collides on `COL_Box_` and `COL_Hull_` shapes from its art; the only hand-made shapes left are the rover's wheel balls, which roll, the parked rover's box, and gameplay sensors |
| Moving parts | the dish's `PART_Mount` and `PART_Dish`, the habitat's `PART_Hatch` (opens for a vehicle in the airlock) |
| Lamps | the light masts' floods and the hangar's downlights are glTF spot lights in candela |
| Workarounds gone | the habitat's hand-made box, the dish's capsule, the solar rows' boxes, the lander's box, the Fallback Start settings |

## What worked

- **Art conventions carry the whole job.** `COL_`, `PART_` and `_LODn` node names meant no engine code for any of it: the Blender scripts name nodes, the importer reads them, the scene sets `Collider3D` to `Mesh`.
- **Levels need no tuning.** The importer measures each level's error against the full mesh, so a decimated level that is rough shows only farther away. No distance per mesh was set by hand. `show lod` from the Start Camera shows rocks at level 2, the dish and the far masts at 2, crates, the solar rows and the habitat at 1, and the hangar at full. The median frame went from 1.35 ms at `r.LodError 0` to 1.05 ms.
- **Lamps in candela.** One glTF light per lamp group lit the hangar floor to about 150 to 300 lux, as the art brief asked, with no scene-side light entities. With the sun off, the hangar floor and the ground round the lander's light mast, a pool about 20 m across, still read in the lamps' light.
- **A moving body on art collision.** The rover drives on the chassis box from its art exactly as on the hand-made box it replaced.

## Problems found

1. **A level's error was measured along each corner's normal.** A corner past a cut-off edge read the far side of the other mesh and gave a huge error, so a structure never left its full level. Fixed: the error is now the distance to the nearest point of the other surface.
2. **Levels come only from the art.** A mesh without `_LODn` nodes draws its full triangles at every distance; every asset needs its script to make them. A collapse in the importer would cover meshes from anywhere.
3. **One collapse ratio for hard surfaces is crude.** A half and a quarter of the triangles is fine for rocks; on vehicles and structures it bends thin parts first, so the hangar keeps its full level from the Start Camera (R.91). Building the structures again at lower detail was tried first: it needed build code that knows its level and still left the habitat at its full level.
4. **`COL_` shapes carry no layer, friction or density of their own.** One collider's settings apply to all its pieces, so a vehicle cannot have a rubber bumper on a steel frame.
5. **A view keeps 32 lights.** The art had to merge lamps into one light per group (one spot for a mast's six floods).
6. **Vehicles and rocks still bake base color only.** The engine reads the full material; the vehicle and ground scripts were not moved to it (R.90).
7. **The hangar keeps its full level near the base.** Its collapsed levels err by more than a pixel from the Start Camera, where the habitat's first level already shows (R.91).
8. **A dithered band on the hangar's curved roof** in the orthographic plan view, with or without levels; it looks like the sun's shadow where the roof turns away from it.

## Gaps still open

| Gap | Where it is tracked |
| --- | --- |
| Scattered rocks are one entity each, 21,000 in Outpost | Backlog, R.61 |
| The scene was laid out by a script, not in the editor | Backlog |
| Small rocks have no collision | Backlog |
| Debug shapes added in a fixed step never show (`show outpost.route`) | Backlog |
| Height maps and height fields are built on the game thread in the first step | Backlog, R.31 |
| The compass and HUD messages are drawn and worded in code | Backlog |

## What to change first

1. Static instance lists for scattered meshes (R.61): the biggest cost left in the scene.
2. A collapse at import for meshes without levels.
3. Per-piece physics settings on `COL_` nodes, read from glTF extras.
4. The vehicle and ground scripts moved to the full material.
