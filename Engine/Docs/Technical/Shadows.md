# Shadows

In `moon`, the sun casts shadows. They are as sharp as the screen can show, near the camera and far away.
This page shows how to turn shadows on, adjust them to your scene, and fix common problems.

## Turn shadows on

1. Add a Directional Light to the scene. Its `bCastShadows` property is on at the start.
2. Make sure that `bCastShadows` is on for each mesh that must cast a shadow.

Every lit mesh receives shadows.

## Tune shadows

The camera sees shadows up to the `Distance` of the light. A long distance does not make near shadows less sharp.

1. Select the Directional Light.
2. Set `Shadows.Distance` to the farthest place where the player must see a shadow.
3. If the shadows take too much time in a scene where a lot moves, decrease `Shadows.Sharpness` to 0.5. Edges get softer.

These values fit a landscape of 1.5 km:

```toml
[Components.DirectionalLight]
Shadows.Distance = 150000.0
```

## Fix a problem

| Problem | Fix |
|---|---|
| Soft or blocky edges | Increase `Sharpness`. If that changes nothing, the shadow map is full: see `show shadow.levels` |
| Dark stripes on lit surfaces | Increase `DepthBias` by 0.25 |
| Dark stripes on slopes only | Increase `NormalBias` by 0.25 |
| A gap between an object and its shadow | Decrease `DepthBias` and `NormalBias` |
| Shadows stop in the distance | Increase `Distance` |
| Shadows are fully black | Add a Sky Light or a [Sky](Sky.md). See [Light and Exposure](Light.md) |
| A lamp has no shadow | Only the sun and the moon cast shadows |
| `GPU.Shadows` is wide in each frame | See [What costs time](#what-costs-time) |

## What costs time

The engine keeps the shadows that it drew. A scene that stands still draws none, also when the camera turns or flies, except for what comes into view.

| What happens | What the engine draws again |
|---|---|
| Nothing moves | Nothing |
| The camera moves | The shadows that come into view |
| A mesh moves, appears or changes | The parts of the map that it touches |
| Plants sway in the wind | A quarter of the parts with plants in each frame |
| The sun turns by a tenth of a degree | All shadows in view |

So let a sun of a day and night cycle turn slowly. A sun that turns more than a tenth of a degree each second draws all shadows in each frame. `show shadow.updates` shows in red what the engine drew in this frame.

So shadows cost almost nothing where little changes. They cost the most where everything moves, or where the sun turns quickly. To look up a page also takes each lit pixel a little time.

## Reference

These properties are in the `Shadows` group of a Directional Light:

| Property | Default | Effect |
|---|---|---|
| `Distance` | 20000 cm | How far from the camera shadows reach |
| `Sharpness` | 1 | How many points of the shadow map a pixel of the screen gets, along one side. From 0.1 to 4 |
| `DepthBias` | 0.5 | Moves shadows away from the light to remove stripes |
| `NormalBias` | 0.5 | Moves the point that the engine tests away from the surface, to remove stripes on slopes |

The `r.ShadowCache` setting keeps shadows between frames. It is on at the start. Turn it off to find out if kept shadows cause a problem.

| Counter | Counts |
|---|---|
| `Render.ShadowPages.Seen` | Pages of the map that the camera needs |
| `Render.ShadowPages.Drawn` | Pages drawn in the frame |
| `Render.ShadowPages.Missing` | Pages that the camera needs and that had no room |
| `Render.ShadowPages.Tiles` | Tiles that meshes were drawn into |
| `GPU.Shadows` | The time to draw them. `GPU.Shadows.Pages` finds which ones, `GPU.Shadows.Copy` puts them into the map, and `GPU.Shadows.Mark` finds what the camera needs next |

## How it works

The engine draws the scene from the direction of the sun into a depth image, the shadow map. A pixel is in shadow when the map has something closer to the sun.

A point of the map is about as wide as a pixel, and a surface that leans away from the sun changes its depth within it. So the engine compares each of the 16 points around a pixel with the depth that the surface itself has there. A wall then does not shade itself, and the biases can stay small. Large biases make the shadows on a wall shorter. Simpler triangles of [Selene](Selene.md) can lie a little behind the full surface that casts the shadow. The engine knows how far, and allows for just that.

One image that is sharp near the camera and also reaches the horizon would be far too large. So the map is **virtual**: only the parts that the camera sees exist.

- The map has up to 16 **levels**. In the first one a texel is 1.25 mm wide, and in each next one twice as wide. A pixel uses the level whose texels are about as wide as the pixel itself.
- Each level is a square of 64 by 64 **pages** around the camera. A page has 128 by 128 texels.
- The pages are in one image, the **pool**. It has room for a page for each 39 by 39 pixels of the screen, from 256 to 2048 pages.

In each frame, the GPU does these steps:

1. **Find what changed.** It marks the pages that a changed mesh touched, before and after the change. Where a texel is wide, a small movement does not show. Such a page waits until the mesh has moved by about half a texel, or by what its [detail rules](DetailRules.md) say.
2. **Update the pages.** It keeps the pages that are still true, and gives a place in the pool to those that the camera needs for the first time. The pages that nobody looked at for the longest time make room.
3. **Cull.** The passes that cull the meshes for the camera do so for each level too, with [Selene](Selene.md) by cluster. They skip all that touches no page that is drawn in this frame: first whole [groups of meshes](Renderer.md#how-culling-works), then single ones. The shadows of plants in the wind use simpler triangles than those of other meshes, as nobody sees it while they move.
4. **Draw.** Meshes go into **tiles** of 4 by 4 pages. A triangle that covers many pages is then drawn one time and not many times. When there are too few tiles, what moves by itself comes first. Pages with only plants in the wind take turns: each one is drawn every fourth frame, and keeps its last shadow until then.
5. **Copy.** The pages go from the tiles into the pool.
6. **Mark.** After the picture is drawn, its depth tells which pages the camera sees. The next frame has them.

A page is thus there one frame after the camera first needs it. Until then a pixel uses the next level that has a page. The last level always exists around the camera, so no pixel is without a shadow.

When the camera needs more pages than the pool has, all shadows get coarser in steps of a quarter of a level, until they fit. They get sharp again when there is room.

At 1280 x 720 the pool takes 40 MB and the tiles 58 MB. At 1920 x 1080 the pool takes 88 MB.

## Debug

| Command | Shows |
|---|---|
| `show shadow.levels` | Which level each pixel uses |
| `show shadow.pages` | Each page in its own color |
| `show shadow.updates` | Which pages the engine drew in this frame |

[View Modes](Views.md#shadows) explains the colors. If you see much red in each frame, look for a mesh that your code moves without need.

## Limits

- Point Lights, Spot Lights, and Sky Lights do not cast shadows.
- Only one sun casts shadows: the brightest Directional Light, or the one on the entity of a [Sky](Sky.md). At night, the moon of the sky casts them.
- The number of points of the map is as high as the screen needs, so an edge can move by a pixel when the camera comes closer.
- The sun turns in steps of a tenth of a degree for the shadows, as long as it turns slowly.

## Source

| Type | Responsibility |
|---|---|
| `FShadowSettings` | The settings of a light |
| `LShadowPagesLibrary` | The levels, and the sizes of the pool and the pages |
| `LVulkanShadowsLibrary` | Records the passes above |
| `ShadowUpdate.slang` | Finds what changed, and updates the pages |
| `Shadow.slang` | Draws meshes into the tiles, and copies the pages out of them |
| `ShadowMark.slang` | Marks the pages that the camera sees |
| `Lighting.slang` | Reads the map for a pixel |

The renderer is in `Engine/Source/Engine/Rendering`.
