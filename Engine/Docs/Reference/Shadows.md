# Inside the Shadows

How the sun's shadows are drawn: the maps the renderer keeps, what it draws each frame, and why. To set them up, read [Shadows](Rendering3D.md#shadows) in Rendering in 3D first; for the frame around them, [Inside the Renderer](Renderer.md).

## The data

The sun's shadows are **cascaded shadow maps**: the view out to the shadow **Distance** is cut into up to four slices along the camera's axis, and each slice gets a **cascade**, a box along the sun's light with a depth map of what the sun sees in it. Near slices are short, so their texels are small and their shadows sharp; far slices are long and coarse.

| Kept by | What |
| --- | --- |
| the renderer | one shadow map of four tiles, two across and two down, each **Resolution** texels across (2048 by default: a 4096² map of 32-bit depth, 64 MB). Every view draws its cascades into it, one tile each |
| each view with perspective and two or more cascades | the **kept map**: one more tile-sized map (16 MB at 2048²) holding the far cascade's still casters from frame to frame, and what it was drawn for |
| each cascade, built each frame (`FShadowCascade`) | its box relative to the eye (center, half width, depth range), its view projection, its split distance, its texel size; for the kept one, its cell and the sun's rounded direction |

With the defaults (Distance 200 m, 4 cascades, Cascade Distribution 0.8, a 60° view at 16:9), the cascades end at 10.6 m, 23.6 m, 53.9 m and 200 m. A texel of the first is about 1.2 cm, one of the kept far map about 32 cm.

## A frame of shadows

```text
BuildCached(view)  the far cascade's key: cell, size, rounded sun ──► kept this frame?  (r.ShadowCache, steady key)
Build(view)        the cascades, each a box fitted to its slice
cull (GPU)         one set of draws per cascade: casters only, slice swept toward the sun, under a texel skipped
shadows (four)     cascades 1..3 drawn into their tiles                          GPU.Shadows.0 .. 2
                   kept map: only the regions under still casters that changed   GPU.Shadows.3
                   kept map copied into tile 4                                   GPU.Shadows.Copy
                   casters moving lately drawn over the copy                     GPU.Shadows.3
meshes             each pixel reads its cascade, filtered, blended at the edges, faded at the end
```

Every shadow pass binds the mesh pages' positions only ([the position-only stream](#the-position-only-stream)). With no shadow casters in the scene, or **Cast Shadows** off on the sun, the whole step is skipped.

## Splitting the view

Where the cascades end comes from `FShadowCascades::GetSplits`, a blend of two rules from the near clip to the Distance:

```text
even      = Near + (Distance - Near) × i / Count            the same length each
growing   = Near × (Distance / Near) ^ (i / Count)          each a fixed factor longer
split i   = lerp(even, growing, Cascade Distribution)
```

Growing lengths give each cascade about the same detail on screen, but leave a short first cascade; the blend (0.8 by default) keeps most of that and gives the first slice some length. A view without perspective has no near and far: its cascades lie around the eye in even steps, both ways along the view.

## Stable cascades

A cascade's box holds the smallest **sphere** around its slice of the view, not the slice itself. A sphere does not change as the camera turns, so the box keeps its size, and its texels keep theirs. The box then moves only in **whole texels** of the world: its center is snapped, in double precision, to the texel grid along the light's two axes across the map. Those axes depend on the sun alone, so the maps never turn with the camera.

```text
slice of the view, turned two ways      sphere around it: the same either way
     ╲    ╱         ─────                       .─────.
      ╲  ╱         ╱     ╲                    ╱    ·    ╲      the box holds the sphere,
       ╲╱                                     ╲         ╱      snapped to whole texels
                                                '─────'
```

A texel of the map then always covers the same patch of ground while the camera moves, so a shadow's edge lands on the same texels and does not crawl. Four texels at each edge are kept free (`EdgeTexels`) for the filter and for surfaces moved along their normals.

| Gives | Costs |
| --- | --- |
| shadow edges stay still as the camera moves and turns | the sphere is larger than the slice, so some texels cover ground the slice never shows |

- **See it:** `show cascades` colors each pixel by the cascade it reads: red, green, blue, yellow from the nearest, gray past the shadows. `Render.CascadesDrawn` counts the cascades drawn in a frame, and the `GPU.Shadows.0` to `GPU.Shadows.3` zones time each.

## Casters in front pressed onto the near plane

A cascade's box is four half widths deep: it starts three half widths toward the sun from its center and ends one past it. A caster can still lie farther toward the sun than that, such as a tall tower or a mountain. The shadow vertex shader clamps every depth to the box's sun side, so such a caster is pressed flat onto it and still darkens what lies behind it:

```text
sun ──►    tower ▓▓▓▓|▓▓      box of the cascade        │
           (outside) |  ◄── pressed onto the sun side   │  ground
                     |___________________________________│
```

| Gives | Costs |
| --- | --- |
| a cascade's depth only has to hold what it shows, so its depth steps stay fine | a huge triangle that crosses the sun side is flattened along with its pieces outside, which can stretch its shadow |

## Reading a shadow

Each lit pixel takes the nearest cascade that holds it. With perspective, a cascade is read only up to its **split distance** along the view; that is what lets each cascade cull its casters to its slice (below). Then:

1. The point is moved out along its normal by **Normal Bias** texels of that cascade (1.5 by default), and toward the sun by **Depth Bias** texels (1 by default), times one plus how steeply the surface leans from the sun, up to five times on faces turned nearly away. This keeps a surface from shadowing itself in stripes ("acne").
2. Nine compared reads, a texel apart, are averaged. Each read is filtered between four texels by the sampler, so the edge softens over about four texels.
3. In the last 8% of the tile at its edges, it blends into the next cascade, so the change in sharpness shows no seam.
4. Over the last tenth of the Distance, the shadow fades out.

The depth is reversed, as in the camera: 1 nearest the sun, 0 farthest.

## Casters culled per cascade

A cascade drawn each frame does not draw everything in its box. A pixel reads it only within its slice of the view, plus the slice before it, which blends into it at its edges. So only what can shade those two slices matters: the **slice swept toward the sun**.

```text
                         sun
                          ↘   ↘   ↘
               planes along the light through the slice's outline
                ↘ ┌────────────┐ ↘
                  │   slice    │       a caster here shades the slice: kept
                  └────────────┘       a caster beside it, or past it from the sun: skipped
camera ◄──
```

`FShadowCascades::GetCasterSlice` gives the eight corners of the two slices; `GetCasterPlanes` turns them into planes facing in: each face of the slice turned away from the sun, and one plane along the light through each edge of the outline the sun sees. Each moves out by four texels plus the normal bias, at most 12 planes, built on the CPU each frame. The GPU's cull tests each caster's sphere against them like any view's planes ([Culling on the GPU](Renderer.md#culling-on-the-gpu)).

The kept far cascade's moving casters cull the same way. Its still casters, and every cascade of a view without perspective, cull against their box with the sun's side left open, so casters in front still land in it.

| Gives | Costs |
| --- | --- |
| a tree behind the camera with the sun ahead casts into no cascade. The Sandbox's 10,000 crates: shadows 0.39 to 0.22 ms on the GPU, 352,000 to 252,000 shadow triangles | up to 12 plane tests per caster and cascade; a caster far toward the sun still lands in every cascade it can shade |

- **See it:** `show shadow.volumes` draws each culled slice and a line from each corner toward the sun. `Render.ShadowDraws` counts the cascade draws with a copy, `Render.ShadowTriangles` the triangles drawn into the cascades, both read back two frames late.

## Casters under a texel skipped

A caster whose bounding sphere is narrower than one texel of a cascade (`GetMinCasterRadius`, half a texel of radius) is not drawn into it: its shadow would cover less than a texel and flicker as it moves. With the defaults that is a radius of about 0.6 cm in the first cascade and 16 cm in the kept far one, so a pebble shadows the ground near the camera but not 100 m away.

| Gives | Costs |
| --- | --- |
| pebbles and small props cost nothing in the far cascades | a dense field of small casters, such as grass, loses its shadow far away |

## The position-only stream

A shadow map needs where each vertex is, nothing else. Each [mesh page](Renderer.md#mesh-pages) keeps positions in one buffer (12 bytes a vertex) and everything else in a second (36 bytes); the shadow passes of opaque casters bind the first alone, and draw every face, whatever the material's sides. Batches are sorted by page first, so a page's shadow draws take one or two calls, not one per way of drawing.

Cut-out casters, whose material has an alpha cutoff, need more: their holes must let light through, so they draw with a shadow pipeline of their own that binds both streams and drops pixels below the cutoff by the base color's alpha. They sort last in their page, so a page's shadow draws are at most two runs, opaque then cut-out (`Render.MaskedShadowDraws` counts the cut-out ones).

| Gives | Costs |
| --- | --- |
| shadow passes read 12 bytes a vertex instead of 48; tangents for normal maps cost lit drawing only | lit drawing binds two buffers |

## The far cascade kept

The far cascade is the largest and the most expensive to draw, and it changes least: from 200 m away, the camera moving a few meters changes nothing in it. So, with perspective and two or more cascades, it is **kept**: drawn into a map of its own, and drawn again only where something changed.

**A box that sits still.** The kept cascade is not fitted to its slice. Its box holds a sphere around the camera that holds the whole view out to the Distance, whichever way it looks, so turning changes nothing. The box snaps in **cells** of 1/16 of its width along the light's three axes (about 41 m with the defaults), with room for the camera to wander half a cell from its middle. Its **key** is its cell, its size and the sun's rounded direction; while the key holds, the map stays valid.

**Regions.** The kept map is cut into 8 by 8 **regions** (about 83 m each with the defaults). Each frame, the instance scene lists the spheres of the still casters that came, went or changed since the map last heard of it: where each was and where each is. The regions those spheres cover are drawn again, as one rectangle around them, culled to that rectangle:

```text
kept map, 8 × 8 regions            a crate moved: drawn again where it was and where it is
 · · · · · · · ·
 · · · · · · · ·                   ┌───┐
 · · ┌─────┐ · ·                   │ ▓ │  regions under its old and new spheres,
 · · │ ▓ ▓ │ · ·  ─────────────►   │ ▓ │  and the rectangle around them, drawn again
 · · └─────┘ · ·                   └───┘
 · · · · · · · ·                   everything else: as it was
```

**Moving lately.** A mesh that moves again within 8 updates of the scene (a frame each) of its last move is **moving lately**. It leaves the kept map, which is drawn again where it was, and is drawn every frame over a copy of the kept map instead. Once it has stayed put for 8 updates it joins the kept map where it stopped. A mesh that moves once, such as a door set open, stays a still caster and only redraws its two places. So a rover driving through a still forest costs the forest nothing, and a falling crate costs its regions twice, not every frame.

**The copy.** The shared map's tile belongs to every view, so it cannot keep anything. Each frame the kept map is copied whole into the far cascade's tile, and the casters moving lately are drawn over it with the depth test.

**Drawn whole** when the key changes (the camera steps into the next cell, the sun turns a step), when the world's origin moves, when the map missed a change of the scene (it was not kept last frame) or holds another scene, and when the allowed level-of-detail error changes ([below](#shadow-levels-of-detail)). A view's kept map unused for 120 frames gives its memory back; if it cannot be made, that view draws the far cascade every frame and logs a warning once.

| Gives | Costs |
| --- | --- |
| a still far cascade costs a copy: the Sandbox's 3,750 crates and 1,250 spheres with 500 bobbing, shadows 0.31 ms drawn every frame to 0.18 ms kept, no region drawn again | one more 16 MB map per view with perspective, copied whole every frame (0.04 ms at 2048² on an RTX 4060) |
| things moving do not break it: Outpost with 10,000 crates all moving, shadows 4.55 ms drawn every frame to 4.07 ms kept | a caster that starts moving redraws where it was, and one that stops redraws where it is 8 frames later; the near cascades still draw everything |

- **See it:** `show shadow.regions` colors each pixel by what its shadow came from: blue for a cascade drawn every frame, green for a kept region, red for a region drawn again this frame, yellow on casters moving lately, gray past the shadows. `Render.ShadowRegionsDrawn` counts the kept regions drawn again in a frame (0 while no still caster changes), `Render.ShadowMovingCasters` the casters drawn over the copy. The `GPU.Shadows.Copy` zone times the copy. `r.ShadowCache false` draws every cascade every frame, to compare.

## The sun rounded

A sun that turns by any amount turns every texel of the kept map, so the map would be drawn whole each frame of a slow day. While the far cascade is kept, the sun's direction is rounded to a **tenth of a degree** in yaw and pitch (and to straight down or up within half a degree of either). Every cascade uses the rounded sun, not just the kept one, so near and far shadows always agree, and the lit surfaces use it too.

A sun that steps faster than that, a fast day and night, would redraw the whole map at every step and pay for the copy as well. So the key must hold still: the far cascade is kept only while the last two changes of its key lay more than a second apart, or the last one is more than a second old (`SteadyKeySeconds`, 1). A camera crossing cells quickly falls back the same way. Otherwise the far cascade is drawn every frame like the others, with the exact sun.

| Gives | Costs |
| --- | --- |
| a slow sun redraws the kept map once each tenth of a degree, not each frame | the sun moves in small steps, which can show as a slight hop of the shadows; a fast-turning sun is not kept at all |

## Shadow levels of detail

Casters use the [levels of detail](Renderer.md#levels-of-detail) too, chosen in the same cull, but not all by the same rule:

| Draws | Allowed error | Why |
| --- | --- | --- |
| cascades drawn each frame, casters moving lately | the camera's: `r.LodError` pixels at that distance | a mesh shadows itself with the shape it shows, so no shadow pokes through its own surface |
| still casters of the kept map | one texel of that map, or the **Depth Bias** in texels if smaller, the same everywhere | the level never changes as the camera moves, so the kept map is not redrawn for it; the error stays within what the bias lifts surfaces by |

With `r.LodError 0`, every caster draws its full mesh, and so does the kept map: changing it redraws the kept map whole.

| Gives | Costs |
| --- | --- |
| far still casters draw coarse terrain and models; Outpost's benchmark redraws 1.59 regions a frame, as many as with its 149,500-triangle terrain mesh | a far still caster can be coarser than what the camera draws, so a shadow's edge may sit up to a texel off its mesh |

- **See it:** `show lod` colors meshes by their level; `Render.ShadowTriangles` gives the triangles drawn into the cascades, two frames late; compare with `r.LodError 0`.

## Next

[Rendering in 3D](Rendering3D.md#shadows) covers the shadow settings. [Performance](Performance.md#light-and-shadows) lists the shadow techniques with their numbers.
