# Vehicles team: report on the art pipeline

This covers the Rover (with its wheel), the Lander, the Crate and the FuelTank. I built each one with a Python script in headless Blender, exported a .glb, read the engine's glTF reader (`FGltfFile.cpp`) and mesh shader (`Mesh.slang`), and checked each file by importing it into an empty scene and rendering it. I did not see the assets inside the engine itself.

## What was easy

- **glTF straight from Blender.** The stock exporter writes what the reader wants. There is no converter step and no engine-only format to learn.
- **A small, standard material.** Base color, metallic, roughness and emission is the model every artist knows. Several materials in one file become several sections, so a part can still be metal or glow on its own.
- **Light in real units.** The reader turns glTF emission into nits (strength times 683), so a lamp at strength 12 and a window at 2 are predictable choices, not guesses.
- **Node transforms are applied.** Parts can be placed freely in the file and the result lands where it should.
- **Scripts as the source.** Every asset rebuilds from nothing in 30 seconds (Crate, FuelTank) to 5 minutes (Rover, Lander, mostly baking). A change to a shared helper, such as the stencil font or the dust, reaches every asset by running the scripts again.

## What was missing, and how I worked around it

- **No normal maps.** All surface detail is either real geometry or painted into base color. Foil crinkles are real geometry: grids pushed in and out and shaded flat, so their facets catch the sun. Panel seams, rivets and stencils are painted. They look right when the sun is behind the camera and flat when it is not.
- **One image slot.** There are no roughness, metal or occlusion maps. Worn paint cannot turn into shiny metal, dust cannot make a surface rougher, and ambient occlusion has nowhere to go. I baked occlusion, grime, edge wear and dust into the base color with Cycles. Where one surface needed two behaviors, I split it into two materials. The Rover has 12 materials and the Lander has 13.
- **No emissive image.** Each glowing material has one flat color. The rover's screens cannot show a display and the lander's windows cannot show a frame between panes, so every lit pane is its own small mesh.
- **No opacity.** The shader always writes alpha 1. The wire-mesh tires cannot be see-through, so the mesh is painted on a solid band and the wheel gets its openness from real spokes.
- **Everything merges into one mesh.** The reader flattens every node and keeps no names or pivots. Wheels are the only moving parts I could deliver: a separate RoverWheel.glb, plus a table of six positions typed by hand into `Assets-Vehicles.md`. Steering, suspension, the dish, the hatch and the lander's ascent stage cannot be separated.
- **No mipmaps.** Images upload with one level and the sampler cannot blend between sizes, so fine patterns shimmer at a distance. I kept the tire weave, foil and radiator grids coarser than I would like. The sRGB decode also happens after filtering, which darkens fine detail slightly. Both are already in `Backlog.md`.
- **1024 px per image.** Even split into three images grouped by material, the Rover's large painted surfaces get about 120 pixels per meter, its frame 180 and its small parts 350. The Lander's get 75 to 150 pixels per meter. The Crate gets 250 and the wheel 430. That is soft for anything the camera walks up to. Each vehicle is about 3.5 MB.
- **No shadows yet, and ambient light is flat.** Shadows are row 5.9 on the roadmap. Without shadows and without reflections of the surroundings, the shadow side of anything is one flat tone, and metal shows only its sun highlight. The occlusion baked into the base color is doing the job that shadows and occlusion maps should do. It is also wrong for parts that move, so the wheel was baked alone and the body was baked with the wheels in place.
- **No LODs and no collision shapes.** Crates and tanks are meant to fall and roll by the thousand (physics is row 5.7), but there is no way to put a simple collision box or a cheaper far-away mesh in the file.
- **Normals are moved by the full node matrix, not its inverse transpose.** Scaling a node unevenly would bend its shading. I applied every transform before export, so all nodes have plain scale.
- **One section per node.** Before I merged parts, the Rover exported 196 nodes, so it would have drawn 196 sections. Now the scripts join parts that share a material before export. The reader could do this itself.

## Other choices worth knowing

- **Our own lettering.** The stencil font is my own: line strokes on a 4 by 6 grid. Decals are projected onto the model during the bake. No font, texture or model came from outside.
- **Front faces -Y, origin at the bottom center.** In the engine the front becomes +X.
- **Budgets.** The Crate and FuelTank stay under the 2,000-triangle prop budget. The Rover is 17,244 triangles with its wheels and the Lander is 9,516, both under the 20,000 vehicle budget.
- **Merged parts.** Parts sharing a material are joined, so each glb has one node per material (a wheel has 4).
- **UVs come from the shapes.** Tubes, lathed parts and foil blankets are unwrapped as they are built; only boxes use automatic unwrapping. This doubled the pixels per meter on the Rover's frame.

## What a real art team needs next, most important first

1. **The full glTF material:** normal maps (with tangents), the metallic-roughness image, occlusion and emissive images. This one change would let us remove most of the workarounds above, cut material counts by half, and make painted detail react to the sun. A sun that moves across a Moon day makes this the top need.
2. **Kept hierarchy with named pivots.** Read the node tree instead of flattening it, keep node names, and let the game find a part by name (for example `Wheel_FL`, `Dish`, `Hatch`). Then wheels steer and spin from one Rover.glb, suspension can travel, the dish can track the Earth and the hatch can open. The hand-typed wheel table goes away.
3. **Mipmaps and sRGB image formats.** Without them, every detailed texture shimmers as the camera moves. This is cheap to add and already planned.
4. **Collision shapes in the file.** Use a naming rule for simple boxes, spheres and convex hulls inside the glb (for example nodes named `COL_*`), for Box3D to read when physics lands. Thousands of falling crates need boxes, not their 1,900 triangles.
5. **Sun shadows.** These are already planned. Until then, baked occlusion stands in, and it is wrong on anything that moves.
6. **LODs.** Read `*_LOD1` and `*_LOD2` nodes and switch between them by distance. Props meant to be scattered by the thousand need them first.
7. **Alpha cutout (glTF alpha mask).** For mesh tires, grilles, ladders seen edge-on, antennas and fences.
8. **Larger images (2048), or shared trim sheets** that tile. A team would use these instead of one unique bake per asset, so that 30 assets do not need 30 sets of unique images.
9. **Per-instance tint or a number parameter.** Then one crate mesh can show "CARGO 01" to "CARGO 40" and different colors without new images.
10. **An engine-side check.** For example, a command that renders a .glb with the engine's own shader, light and exposure to a PNG. Every look decision here was judged in Blender's renderer, which has shadows and soft ambient light the engine does not yet have.
