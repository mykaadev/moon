# Structures team: report on the art pipeline

Six assets made: Habitat, Hangar, SolarArray, CommsDish, LandingPad, LightMast. Each one is built by a script in `Art/Blender/`, baked, exported to `Content/Meshes/`, re-imported into an empty scene, measured, and rendered to `Art/Previews/`. The shared code is `Art/Blender/StructuresCommon.py`. This is what working against the engine's importer was like, written for whoever plans the next renderer and tools work.

## What was easy

- **One file format, read the way Blender writes it.** The engine reads the `.glb` straight from Blender's exporter: meters, Y up, node transforms applied, split normals kept. No converter, no import settings. The round trip (export, re-import, measure) found no differences.
- **Physical materials map one to one.** Principled BSDF base color, metallic, roughness and emission come through as written. `KHR_materials_emissive_strength` is honored, so glow strengths survive.
- **One image per material, not per mesh.** This mattered more than anything else. Because each material can name its own image, a big building can use several 1024 px atlases. The Habitat uses three and the Hangar three; that is what made the stencils readable.
- **No back-face culling.** Open surfaces (the corrugated skin, flat ring pieces, the pad top) render from both sides with the right lighting, so no time went into closing shells nobody sees.
- **Scripts as the source.** Building from nothing in a headless script works well: every asset rebuilds in about a minute, and a change to the shared module (better packing, a fixed decal) reaches all six with one command.

## What was missing

In order of how much it held the art back:

1. **Sun shadows.** The engine draws no shadows. The brief's whole look (low dawn sun, long hard shadows, a dark hangar you drive into) depends on them. Without them, any inside face that points at the sun is lit through the roof. The hangar is dark inside only because its lining is painted almost black (albedo 0.035). Eevee previews show shadows, so they look better than the engine will.
2. **Normal maps.** All small detail is either real geometry (corrugation, ribs, rungs, fins, vents) or painted flat into the base color (panel seams, quilting, tiles, solar cell grids). Painted seams do not catch the light under a low sun. That light is exactly what sells hardware.
3. **Ambient occlusion and roughness or metal images.** Only base color can vary across a surface. Contact shadow, dust and edge wear are all baked into base color. So AO darkens even surfaces in full sun, dust is a color and not a rougher patch, and chipped paint cannot show shiny metal underneath. We split surfaces into extra materials to fake it (bare metal, foil, rubber), and each extra material is another draw.
4. **Mipmaps.** Textures are uploaded with one level and sampled with nearest mip. Panel lines, tile grids, solar cells and stencils will shimmer and sparkle at a distance, and the base is meant to be seen across a 500 m crater. The atlases have fine lines in them on purpose, and those are the worst case.
5. **Light from lamps.** Emission only colors the surface. It lights nothing, there is no bloom, and the brief caps strength at 20. In the engine's units that is about 13,700 nits, while sunlit white paint at 100,000 lux is about 22,000 nits. So a "strong lamp" is dimmer than the wall beside it in daylight, and the LightMast cannot light the ground. Hangar ceiling lamps, pad edge lights and floodlights all wait on real point and spot lights.
6. **Texture size and a second UV set.** With one 1024 px image per material and only `TEXCOORD_0`, a 13 m habitat gets about 1.9 cm per pixel on its hull, even after splitting it into three atlases. Tiling detail on a second UV set (or 2048 px images) would give crisp seams and stencils, with the unique atlas kept for AO and dust.
7. **Collision shapes.** Rocks and crates are meant to fall and roll, and the rover drives into the hangar, but there is no 3D collider component and no naming convention for collision meshes in the `.glb`. Simple boxes and hulls are easy to author (for example `UCX_` or `COL_` objects) once the engine reads them.
8. **LODs and instancing.** There is no LOD support, and every material on every mesh is a separate draw: the Habitat has 16 materials over six meshes, which comes to 32 draws. Repeated parts (16 pad lights, 13 ladder rungs, 6 lamp heads) are merged into the mesh, because nothing can mark them as instances. Several masts or arrays will each pay full price.
9. **Alpha.** Opacity is ignored. Windows are glowing boxes rather than glass, grating is painted slots rather than cut-outs, and decals cannot be separate cut-out cards; they all had to be baked into the atlas.
10. **Hierarchy and moving parts.** The importer flattens every node into one mesh and drops names and empties. The dish cannot turn, the beacons cannot blink, the hatch cannot open, and there is no socket where a future spot light should go.

## What we worked around

- **Everything bakes into base color.** Paint, panel seams, decals (projected from empties), worn edges (from Cycles' bevel node), contact shadow (AO with a ground plane), and dust are all baked by Cycles on the CPU into each atlas as one emission bake.
- **Several atlases per asset, with a density per material.** Hero surfaces (hull, vestibule, floor markings, solar cells) get their own atlas. Plain surfaces (ribs, steel, rubber, glow) get less space. A per-atlas report prints the fill and the centimeters per pixel.
- **Packing fixes.** Big flat rings (hull ribs, the portal, the pad edge) were cut into arc pieces, and window frames into four bars, so the atlas does not waste their hollow middles. Long curved skins (the hangar's corrugation, the solar cells) are laid out by their own meter-based mapping instead of being projected.
- **Fake darkness and fake glass.** The hangar interior is a near-black lining and frame. Windows and lamp lenses are emissive boxes recessed behind frames and hoods.
- **Our own stencil font.** A small stroke font in the shared module draws every label, so no font file is shipped or licensed.

## What a real art team needs next

Ranked by importance:

1. **Sun shadows** (cascaded shadow maps for the directional light). Without them the dawn look and the dark hangar cannot be done properly.
2. **Mipmaps, anisotropic filtering and block compression** (BC7 or similar). This fixes distance shimmer and cuts texture memory: the Habitat's three atlases are 12 MB uncompressed.
3. **Normal maps with tangents**, plus an occlusion, roughness and metal image (glTF `normalTexture` and `occlusionTexture`, and `metallicRoughnessTexture` packed as ORM). With these, wear, dust and AO stop living in the color, and most of the extra materials go away.
4. **Point and spot lights, and bloom.** Ideally lights are placed from named empties in the `.glb`, and emission is in nits without the cap. Then lamps light the hangar floor and the pad at night.
5. **Collision proxies** from a naming convention in the `.glb`, read into the 3D physics.
6. **LODs** (a `_LOD1`/`_LOD2` naming convention or `MSFT_lod`), **instancing** for repeated meshes, and a draw-call budget per asset.
7. **Alpha mask** (cut-out) for grates, fences, decals and foliage-like debris.
8. **Kept hierarchy**: named nodes, sockets and simple node animation, for turning dishes, blinking beacons and opening hatches.
9. **A second UV set** and 2048 px images for hero buildings, or tiling detail textures blended over the unique atlas.
10. **An engine-side asset viewer**: a command that loads one `.glb` under the real renderer, with a sun and an exposure, and saves a screenshot and an import report (triangles, draws, texture memory). Our previews come from Eevee, which has shadows and soft ambient the engine does not. An artist cannot yet see what the game will show without building a level.
