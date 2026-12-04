# Ground team: report on the art pipeline

Terrain, six rocks, two boulders and the Earth for Outpost, all made by Python scripts in headless Blender and loaded through the engine's glTF importer. This is how the pipeline felt from the art side, as it stands today.

## What was easy

- **The glTF route just works.** Blender's stock exporter writes what the importer reads: positions, normals, one UV set, base color factor and image, metallic, roughness, emission. Meters in, centimeters in the engine, no scale fiddling. Node transforms are applied, so nothing had to be frozen by hand.
- **Images inside the .glb.** One file per asset, nothing to lose on the way.
- **Images repeat past their edges.** The terrain could tile its regolith image fifty times across without any special setup.
- **A small material model.** Base color, roughness, metallic, emission: few choices, quick to get consistent across a team.
- **Scripts as the source.** Every asset rebuilds from nothing in seconds to minutes, so changes stay cheap and reviewable. Shared helpers (noise, PNG writing, baking, export, the import-back check) live in one file.

## What was missing

- **Normal maps.** The biggest loss. Rocks and terrain live under a low, hard sun, which is exactly the light that shows surface relief, and the engine can only show the relief that is in the triangles.
- **Mipmaps.** Textures are uploaded with one level. A tiled ground image seen from a standing camera covers hundreds of repeats toward the horizon; without mipmaps it sparkles and crawls in motion.
- **A terrain system.** The terrain is one 150,000-triangle static mesh with one material. No layers or splat maps, no second UV set for a large-scale color pass, no vertex colors, no streaming or LOD, no hole cutting for the base.
- **Instancing and scattering.** The brief wants thousands of rocks. There is no instanced draw of one mesh many times and no tool to place rocks by slope, height or density, so the game code has to do it.
- **Levels of detail.** One mesh per asset at every distance. The boulders at 3,000 triangles are fine near and wasteful far; small rocks would want to drop to 20 to 50 triangles.
- **Collision shapes.** No way to ship a simple hull with a mesh. Rocks need convex hulls; the terrain needs a heightfield.
- **A 16-bit image reader.** The engine's PNG loading turns everything into 8-bit RGBA, so the 16-bit heightmap cannot go through it without losing its precision (256 steps over 32 m would be 12.5 cm steps).
- **Other material images.** No roughness, metallic or occlusion images, so dust on top of a rock and bare rock below cannot differ in roughness, and ambient occlusion has to be painted into the color.
- **An engine-side model viewer.** We checked every asset in Blender (Eevee), whose lighting is close to, but not, the engine's. A viewer in the editor with the game's sun, exposure and ambient would let artists judge the real result.

## What we worked around

- **Relief without normal maps:** each rock and boulder is sculpted as a detailed mesh (40,000 to 330,000 triangles), collapsed to its budget, and the detailed mesh's color and ambient occlusion are baked into the low mesh's one image. Cracks, rock beds, chipped edges and dust are painted that way. Under a low sun the low mesh still reads as faceted rather than finely rough.
- **Terrain detail:** shape does the large-scale work (craters, rims, ejecta, the rise toward the edges catch or lose the light). The ground image is only fine regolith: grains, small stones, faint tiny craters. Large blotches were filtered out of it so the repeats do not show.
- **Aliasing from no mipmaps:** the ground image's fine contrast was kept low on purpose, which costs some crispness up close.
- **Triangles where they matter:** the terrain was built at full heightmap resolution (525,000 triangles) and collapsed to 149,500, which keeps crater rims sharp and spends few triangles on the flat base area. The edge was pinned so the square stays square.
- **Heightmap and mesh agreement:** the physics heightmap is the exact source the mesh was built from; after the collapse, the mesh stays within 2 cm of it on average and 17 cm at worst for 99% of its vertices.
- **The Earth:** clouds, ice and land are all in one color image, so the clouds cannot move or cast real shadows, and there is no atmosphere glow at the edge. A faint cloud shadow is painted in. Its origin is its center, not its bottom as the brief's general rule says, because the game scales it and places it in the sky.
- **Previews:** under one hard sun and nothing else, the shadowed sides of the rocks are pure black and merge with the black background, so thin lit faces read as paper flaps. The previews keep the black background but add a faint, even sky light (about what an ambient term gives), so the shapes read. The game will need the same: a small ambient or earthshine term, or the shadow sides of everything on the ground disappear.
- **Counting:** the exporter drops a few degenerate triangles, so Blender's count and the file's count can differ by a handful (Rock04: 500 in Blender, 496 in the file). The asset list gives the file's count.

## What a real art team needs next, by importance

1. **Normal maps** (with tangents from the importer). Without them every rock and every crater wall looks smoothed under the low sun this game is built around.
2. **Mipmaps and anisotropic filtering** for every texture. Small engine change, large visual gain on the ground.
3. **Instanced drawing plus a scatter tool.** Thousands of rocks need one draw per mesh type, and artists need to place them by rules (density, slope, distance from the base), not by hand.
4. **A terrain system:** heightmap-driven, in chunks with LOD, with two to four material layers blended by a splat map, a large-scale color image, and holes for buildings. The heightmap we hand over is ready for it.
5. **Collision from art:** convex hulls for rocks (generated on import or authored), a heightfield for the terrain, and a 16-bit PNG (or raw) reader for it.
6. **LODs** for meshes, generated on import or authored, with a distance or screen-size switch.
7. **Roughness, metallic and occlusion images** (the standard glTF slots), so dust, rock and metal can differ inside one material.
8. **An engine model viewer** in the editor with the game's light, exposure and ambient, plus triangle and texture counts.
9. **A planet material** for the Earth in the Atmosphere phase: a separate moving cloud layer, an atmosphere rim, city lights on the night side.
10. **Larger images** (2048 and up) for hero assets and the terrain's large-scale color.
