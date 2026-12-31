# View Modes

A view mode changes how the picture looks, to show you one thing: the light, the triangles, how detailed far meshes are.
An overlay adds lines or text on top of the picture.
Use them to find out why something looks wrong or draws slowly.

## Turn on a view

In the editor, click the eye in the bar at the top of the viewport. This **Show** menu has, from top to bottom:

- The view modes, of which one is on at a time: **Lit**, **Unlit**, **Wireframe**, **Lighting** and **Complexity**. Click **Other Modes** to see the rest.
- What you switch often, such as the grid and the icons.
- The overlays in groups. Click a group to open it. It shows how many of its overlays are on.

The menu stays open while you choose. Click beside it or press `Esc` to close it. The button is blue while the mode is not **Lit**; rest the mouse on it to see the name.

In a game, press the `` ` `` key to open the command bar, and type a command:

| Command | Effect |
|---|---|
| `show` | Lists every mode and overlay |
| `show complexity` | Goes to a mode |
| `show lit` | Goes back to the normal picture |
| `show probe` | Turns an overlay on or off |
| `show all`, `show none` | Turns all overlays on or off |

To start a game in a mode, add `-Exec="show complexity"` to the command line.

The modes that use a color scale show a legend at the bottom of the picture.

A Shipping build has no view modes.

## Which view to use

| Question | View |
|---|---|
| Why is this too dark or too bright? | `exposure`, `probe` |
| Why is this sound soft or dull? | `sounds` |
| Why does this shadow look bad? | `shadow.levels`, `shadow.pages` |
| Why is the frame slow? | `complexity`, `overdraw`, `triangles`, `draws`, `clusterlevels`, `occlusion` |
| Which things does the engine skip together? | `groups` |
| Does this mesh draw in clusters, and which of them does the engine skip? | `clusters`, `clusterblocks`, `clustercull` |
| How exact is the shape of this far mesh? | `clusterlevels`, `detailerror` |
| Is this texture too large? | `mips`, `textures` |
| Why does something change each frame? | `moved`, `uploaded`, `shadow.updates` |
| Why does this edge flicker, or leave a trail? | `velocity`, `history`, `thin`, `pixel` |
| Is this normal map the right way up? | `normals` |
| Where does the wind blow, and how strong is it? | `wind.arrows`, `wind.gusts`, `wind.sources` |
| Why does this plant bend? | `wind.arrows`, `wind.pushes` |
| Are the parts of this model set up? | `parts` |

To measure how long a frame takes, see [Profiling](Profiling.md).

## Basic modes

| Command | Shows |
|---|---|
| `show lit` | The normal picture |
| `show unlit` | The base colors, with no light |
| `show wireframe` | The edges of the triangles |
| `show lighting` | The light alone, as if every surface were gray |
| `show normals` | The way each surface faces, normal maps included. In 3D the color is the direction in the world. In 2D a sprite has the colors of a normal map: red faces right, green faces up and blue faces you |

![Gray boxes and balls at night, with the light of a few lamps on them](../Images/ViewLighting.jpg)

## Exposure False Color

`show exposure` shows how far each pixel is from middle gray, in stops. One stop is double or half the light.

| Color | Meaning |
|---|---|
| Purple, indigo, blue | 5 to 3 stops too dark to see well |
| Cyan, gray-green | 2 or 1 stops darker than middle gray |
| Green | Middle gray |
| Pink, yellow | 1 or 2 stops brighter than middle gray |
| Orange, red, light pink | 3 to 5 stops brighter |
| Near black, white | Detail is lost |

Aim for green on the thing that the player must look at.

## Complexity

`show complexity` counts how many layers the GPU draws on each pixel.

| Color | Layers |
|---|---|
| Dark red | 1 |
| Red | 4 |
| Orange | 8 |
| Yellow | 16 |
| White | 64 or more |

![Rows of crates and walls: the far ones bright yellow, the near floor dark red](../Images/ViewComplexity.jpg)

Large yellow or white areas are slow. Look for many sprites or meshes on top of each other.

## Overdraw

`show overdraw` counts how many times the GPU works on each pixel for the meshes alone, with the colors of [Complexity](#complexity). A nearer mesh that is drawn first hides the ones behind it, so they add nothing.

## Triangles

`show triangles` gives one color to each triangle. When you see only noise, the triangles are smaller than a pixel. Then the mesh has more detail than the picture can show. See [Selene](Selene.md#how-detail-changes-with-distance).

## Cluster Levels

`show clusterlevels` shows how detailed each part of a mesh is drawn. [Selene](Selene.md) picks the detail for each cluster, so the near side of a mesh can use more triangles than its far side.

| Color | Triangles |
|---|---|
| Red | The full mesh |
| Orange | Made simpler once, to about half |
| Yellow | Twice |
| Green | Three times |
| Cyan, blue, violet, purple | Four to seven times. Purple is also anything above |

A mesh of up to 128 triangles in each material is one cluster and stays red.

## Pixels Astray

`show detailerror` shows how far each cluster is from the full mesh, in pixels.

| Color | Error |
|---|---|
| Gray | None. This is the full mesh |
| Violet, blue, cyan, green | Less than 1 pixel |
| Yellow | From 1 to 2 pixels |
| Orange, red | More than 2 pixels |

With the default `r.DetailError` of 1 nothing is yellow, orange or red.

## Mip Levels

Each texture has smaller versions of itself, named mip levels. `show mips` shows which one the GPU uses.

| Color | Version |
|---|---|
| Red | Full size |
| Orange, yellow, green | Half, quarter, and eighth size |
| Cyan to purple | Smaller versions |
| Gray | No texture |

If a texture is never red, even close to the camera, you can make the file smaller.

## Shadows

Three views show the shadow map of the sun, which has levels and pages. See [Shadows](Shadows.md#how-it-works).

`show shadow.levels` shows which level each pixel uses. The legend has the width of one texel of the map. The sharpest levels are near the camera. After the eighth level, 16 cm, the colors start again with red. Gray has no shadow.

![A field of crates and pillars in bands of color, from the sharpest level near the camera to coarse ones far away](../Images/ViewShadows.jpg)

`show shadow.pages` gives each page its own color. A page is about as large as 128 pixels on the screen, less on surfaces that the sun hits at an angle.

`show shadow.updates` shows what the engine did with the pages in this frame:

| Color | Meaning |
|---|---|
| Green | The engine kept this page |
| Red | The engine drew this page |
| Yellow | The page of the right level is not there yet, so the pixel uses a coarser one |
| Gray | No shadow |

## Lights per Cell

`show lights.cells` shows how many point and spot lights the engine tests for each pixel.

| Color | Lamps |
|---|---|
| Gray | None |
| Purple | 1 |
| Blue, cyan, green | 2 to 3, 4 to 7, 8 to 15 |
| Yellow, orange, red | 16 to 31, 32 to 63, 64 or more |
| White | 256 or more. The engine leaves some out |

The blocks that you see are the cells of the light grid. See [Inside the Renderer](Renderer.md#how-point-and-spot-lights-work).

## Draws and Instances

`show draws` gives one color to each GPU draw. Meshes or sprites with the same color draw together, which is fast.

`show instances` gives one color to each mesh in the scene.

## Occlusion

`show occlusion` shows how the engine found each mesh.

| Color | Meaning |
|---|---|
| Blue | The mesh was also visible in the last frame |
| Orange | The mesh came into view in this frame |

## Scene Groups

`show groups` gives one color to each scene group. A group holds up to 64 things that stand close together. The engine tests a group first, and the things in it only when the group can show.

A good group is a small patch of the level. Very large things have groups of their own, and so do things that have moved. When many things of one color lie far apart, the engine can skip less.

## Clusters and Cluster Culling

These modes show the parts that [Selene](Selene.md) cuts each mesh into.

`show clusters` gives one color to each cluster. A mesh of one cluster is gray.

`show clusterblocks` gives one color to each block of 64 clusters. The engine tests a block first, and its clusters only when the block can show. So a block should be one patch of the mesh, not many small spots.

`show clustercull` shows what the engine does with each cluster. It draws the skipped clusters too, so you can see them.

| Color | Meaning |
|---|---|
| Green | Drawn |
| Blue | Outside of the view |
| Orange | All its triangles face away from the camera |
| Red | Behind other things |
| Gray | The mesh is one cluster |

From the camera itself almost all is green, because you cannot see what is skipped. Type `show culling.freeze` and move the camera to look from the side.

## Moved and Instances Uploaded

These modes show the meshes that cost time because they change.

| Command | Color | Meaning |
|---|---|---|
| `show moved` | Red | The mesh moved in this step |
| `show uploaded` | Orange | The CPU sent the mesh to the GPU in this frame |
| Both | Gray | The mesh did not change |

## Velocity

`show velocity` shows how far each pixel of a moving mesh moved since the last frame. [Smooth edges](AntiAliasing.md) need this.

| Color | Pixels |
|---|---|
| Gray | The mesh did not move by itself. The camera can still move it on the screen |
| Purple, blue | Less than 1 |
| Cyan, green, yellow | From 1 to 8 |
| Orange, red | 8 or more |

A mesh that moves but stays gray leaves a trail.

## Smoothing History

`show history` shows how much of the frames before each pixel kept.

| Color | Kept |
|---|---|
| Green | All |
| Yellow | Nearly all |
| Orange | Some. The rest did not fit to the pixels around it |
| Red | None. The pixel came into view in this frame |

Orange along the edges of things that move is normal.

## Thin Pixels

`show thin` shows which pixels the smoothing of edges marks as thin. A wire that is thinner than a pixel is missing in some frames. A marked pixel keeps its past, so the wire does not flicker.

| Color | Meaning |
|---|---|
| Green | The mark is strong. The pixel keeps its past |
| Yellow | The mark is weak. The pixel keeps a part of its past |
| Gray | Nothing thin is here |

Green along wires and fences is normal. A wire that flickers and is gray has no mark.

## Overlays

The editor shows **Light Ranges** until you turn them off. A game does not show them unless you turn them on.

When you click **Play**, the viewport shows only the game, in the Lit mode and with no overlay. You can turn on a mode or an overlay while it plays. It lasts until the game stops. Press F8 to free the view, and the modes and overlays of the editor are back.

| Command | Name | Shows |
|---|---|---|
| `show probe` | **Brightness Probe** | The brightness under the mouse, in edit mode and in Play. Works in the Lit, Lighting, Exposure False Color, and Smoothing History modes |
| `show pixel` | **Magnified Pixel** | The pixel under the mouse and those around it, much larger. See [Magnified Pixel](#magnified-pixel) |
| `show wind.arrows` | **Wind Arrows** | Which way the air moves over the ground, and how fast. See [Wind](#wind) |
| `show wind.gusts` | **Gust Map** | How fast the air moves, as colors on everything it touches |
| `show wind.sources` | **Wind Sources** | How far each Wind Source reaches, and which way it moves the air |
| `show wind.pushes` | **Pushed Plants** | Where something pushes plants aside, and which way |
| `show lights` | **Light Ranges** | Where each lamp ends, in orange, and where it still gives 10 lux, in yellow. Lines behind walls are faint |
| `show culling.freeze` | **Frozen Culling** | Keeps the current set of visible meshes, so you can fly out and see what the engine skips |
| `show parts` | **Mesh Parts** | The parts of models. Red is a name that is not in the model. Orange is a part that no entity draws |
| `show textures` | **Resident Textures** | The textures in GPU memory, with the largest first |
| `show colliders` | **Static Colliders** | Collision shapes that do not move |
| `show bodies` | **Moving Bodies** | Physics bodies that move |
| `show triggers` | **Triggers** | Areas that detect things |
| `show contacts` | **Contacts** | Where bodies touch |
| `show velocities` | **Velocities** | The speed and direction of each body |
| `show areas` | **Areas** | Where the terrain is clear or has a hole |
| `show water` | **Water Surfaces** | Where the surface of each [water](Water.md) is, and which way it flows |
| `show floating` | **Floating Bodies** | How strongly water pushes each thing that [floats](Water.md#let-things-float) |

### Wind

These four overlays show the [wind](Wind.md) that the plants feel. They are drawn over any mode, and work together.

![A meadow with two walls. Arrows and colors on the grass show that the air is slow behind the walls and fast in the gap between them](../Images/ViewWind.jpg)

**Wind Arrows** puts an arrow on each square of the ground. Far away the squares are larger, so the arrows stay readable. A longer arrow means faster air, and slow air has a faint arrow. Gold arrows are where a Wind Source moves the air. The arrows lie flat, so they do not show air that goes up or down. They are on the ground that the picture shows, and grass does not hide them.

**Gust Map** has one color for each speed:

| Color | Speed of the air |
|---|---|
| Blue | 125 cm/s or less |
| Cyan | 250 cm/s |
| Yellow | 500 cm/s, a breeze |
| Orange | 1000 cm/s |
| Red | 2000 cm/s or more |

The colors show the air and not the plants. So a stone has a color too, although it does not bend.

**Wind Sources** draws a ball around each Wind Source, as large as its `Radius`. The arrows in it show its `Flow`: along, outward or around.

**Pushed Plants** is purple where something pushes plants aside. The stronger the color, the harder the push. Small arrows show which way. Both fade while the plants stand up again.

### Magnified Pixel

`show pixel` draws the pixel under the mouse, and two pixels on each side of it, much larger.

![A wire in front of the sky. A box beside the mouse shows a few pixels as large squares, with eight dots in the middle one](../Images/ViewPixel.jpg)

[Smooth edges](AntiAliasing.md#how-it-works) look at eight places in each pixel, one in each frame. Each dot is one of these places, in the color that its frame saw there. The large dot is the newest one. The color of the pixel is the average of many frames, so on the edge of a wire some dots have the color of the wire and others the color behind it.

It works in the same modes as the Brightness Probe. Without smooth edges it shows no dots.

The viewport of the editor also has **Grid**, **Sprites**, **Icons**, **Camera frames**, and **Bounds**.

The grid stays in one place in the world, so you can measure with it. A small square is 1 meter wide and a large one is 10 meters wide. Squares of 10 centimeters show when you are near, and squares of 100 meters when you are far. The colored lines are the axes through the origin.

The **Debug Draw** panel has the same overlays in one list. **Show All** and **Hide All** set them at once.

The **Show** menu of the editor saves its overlays in the `debug.Show` setting, which the world module registers as `FWorldDebugSettings`. The session's debug drawing reads it as it starts and after each change. The console and the view modes change only this run.

[2D Rendering](Rendering.md) shows how to add an overlay of your own.

## Source

| Type | Responsibility |
|---|---|
| `MRenderViewRegistry` | The registry of modes. `LRenderViewsLibrary::AddMode` makes each mode a debug category too |
| `LRenderViewsLibrary` | The renderer's own modes and overlays, and their legends |
| `SDebugDrawSubsystem` | Keeps which views are on |
| `DebugViews.slang` | The colors |

The renderer is in `Engine/Source/Engine/Rendering`.
