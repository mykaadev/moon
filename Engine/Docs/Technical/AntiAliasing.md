# Smooth Edges

A pixel is either on a mesh or beside it, so an edge looks like a staircase, and a wire far away like a row of dots.
`moon` smooths this. It is on at the start for all 3D views with perspective.
This page shows how to turn it off, how to fix common problems, and what it costs.

## Turn it off

Type `r.AntiAliasing false` in the command bar. To keep it off in your project, put it in `Config/Project.ini`:

```toml
[r]
AntiAliasing = false
```

Views without perspective, such as 2D games and the flat views of the editor, are never smoothed. The [view modes](Views.md) that show data, such as `show clusterlevels`, are not smoothed either.

## Fix a problem

| Problem | Fix |
|---|---|
| A moving thing leaves a trail | Type `show velocity`. If the thing moves and is gray, the engine does not know that it moves. See [Limits](#limits) |
| Fine detail is a little soft while the camera moves | This is normal. It gets sharp when the camera stops |
| Something small flickers | Type `show thin`. Green pixels keep their past. If the thing is gray, type `show history`. Orange and red pixels cannot keep their past. If the thing is very bright and thinner than a pixel, make it larger or darker |
| The frame takes too long | The cost grows with the number of pixels. See [What it costs](#what-it-costs) |

## What it costs

The pass costs about the same in a full scene as in an empty one, because it works on the finished picture. The cost grows with the number of pixels. Meshes that move take a little longer to draw, because they write their velocity.

It needs 22 bytes of GPU memory for each pixel: 20 MB at 1280 x 720, and 46 MB at 1920 x 1080.

## What it gives

Wires that are thinner than a pixel gain the most. Fences and rocks far away gain a lot too.

With it off, a camera that stands still shows a picture that does not change at all. With it on, fine parts change very slightly from frame to frame, which is hard to see.

## How it works

Each frame draws the scene a part of a pixel aside. There are eight places, spread evenly over the pixel, and then they start again. So over eight frames each pixel sees eight points of the scene. The engine blends each new frame into the picture of the frames before, the **history**. A new frame counts for 5 percent, and for up to 10 percent where the picture moves.

1. **Find where the pixel was.** A mesh that moved writes its velocity together with its light. Everything else moves only because the camera does, so the depth of the pixel is enough to find its old place. On an edge, the velocity of what is in front counts.
2. **Read the history there.** If nothing moved, the engine reads the pixel as it is, so a still picture does not get soft.
3. **Reject what is old.** A color that does not fit to the nine pixels around it comes from something that is gone. The engine moves such a color toward them until it fits.
4. **Keep thin things.** A wire that is thinner than a pixel is missing in some frames. Step 3 would then remove it. So a second image marks the pixels that showed something thin in the last frames, and these keep their history. Something that moves by itself is marked only when what is next to it on both sides lies behind it, so the bright rim of an arm leaves no outline.
   When the light changes at once, as in a flash of lightning, what they keep changes with it. The engine sees this in the brightness of the picture's tiles of 32 by 32 pixels: another light changes all tiles around a pixel, and something that comes or goes changes only some.
5. **Blend.** Very bright light counts less in the average, so one bright point does not flicker.

This happens after the fog and before the exposure and the bloom, so these work on the smooth picture. The grid, the outlines, the debug shapes and the UI draw later and are not blended.

Culling, the choice of detail and the light grid use the view without the shift. With it, things at a border would come and go.

## Debug

| Command | Shows |
|---|---|
| `show velocity` | How far each pixel of a moving mesh moved |
| `show history` | How much of the history each pixel kept |
| `show thin` | Which pixels are marked because something thin is there |
| `show pixel` | The pixel under the mouse, much larger, with what each frame saw at its place in it |

[View Modes](Views.md#velocity) explains the colors.

`GPU.AntiAliasing` in [Profiling](Profiling.md) is the time that the pass takes.

## Limits

- Something very bright that is thinner than a pixel, such as the rim of a pillar with the sun behind it, shows only in some frames. It can leave faint dots along the edge.
- Only meshes that move as a whole have a velocity. An image that changes on a mesh, such as a flipbook, has none and gets a little soft.
- After a cut to another camera, the first frames show edges that are not smooth.

## Source

| Type | Responsibility |
|---|---|
| `LAntiAliasingLibrary` | Where in the pixel each frame draws, and how much a new frame counts |
| `LVulkanAntiAliasingLibrary` | Keeps the images of each view and records the pass |
| `AntiAlias.slang` | Blends a frame into the history |
| `MeshSurface.slang` | Works out the velocity of the meshes that moved. `Visibility.slang` writes it, or `Mesh.slang` when `r.VisibilityBuffer` is off |

The renderer is in `Engine/Source/Engine/Rendering`.
