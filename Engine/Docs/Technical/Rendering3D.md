# 3D Rendering

A 3D scene uses the same entities and components as a 2D scene. You place meshes, add a camera and lights, and the engine draws them.
This page shows how to put a model on the screen, prepare it for the engine, and build large worlds.

## Show a mesh

1. Put a `.gltf` or `.glb` file in the `Content` folder of your project.
2. Drag the mesh from the Content Browser into the viewport.
3. Right-click in the viewport and select **Place Here > Light > Directional Light**.
4. Do the same for **Sky Light**. For a real sky, use a [Sky](Sky.md) in place of both lights.
5. Select **Place Here > Camera**.
6. Select the camera, and set `Projection` to `Perspective` in the **Details** panel.

In C++, add a Static Mesh component to an entity. `RockMesh` is the asset id of the mesh:

```cpp
FEntity Rock = GetWorld().CreateEntity("Rock");
Rock.AddComponent<CTransformComponent>().Local.Location = FVector(500.0f, 0.0f, 0.0f);
Rock.AddComponent<CStaticMeshComponent>().Mesh = RockMesh;
```

The X axis points forward, Y points right, and Z points up. One unit is one centimeter.

To make the scene bright or dark, see [Light and Exposure](Light.md).

## Common tasks

### Change the color of one mesh

Set `Tint` on the Static Mesh component. It multiplies the color of the material.
`EmissiveScale` does the same for the parts that shine. A value of 0 turns them off, together with the lights in the model file.

### Give a mesh another material

A model comes with its own materials. To draw it with one of yours, make a `.material` file in `Content`. It becomes a `.asset` file:

```toml
[Material]
Color = "#C8553DFF"
Roughness = 0.6
```

Then set `Material` on the Static Mesh component. The material covers the whole mesh. `Tint` still multiplies its color. Clear `Material` to see the model's own materials again.

A material can be based on another one. The file then holds only the values that differ, and every other value follows the first material:

```toml
[Material]
BasedOn = "c8553d00-1111-4222-8333-444455556666"
Color = "#4D84BCFF"
```

`BasedOn` is the asset id of the other material, from the head of its `.asset` file. When you save a material file, the open scene shows the change, also on the materials that are based on it.

You can also change the values in the editor. Double-click the material in the **Content Browser** to open it in its own tab. An arrow is beside each value that the material changes. Select it to go back to the value of `BasedOn`.

The picture and the scene follow the value as you drag it. The editor saves the file when you release the mouse button. Ctrl+Z takes the change back, as it does a change of the scene. A material of a module cannot change: duplicate it into your project first.

Over the picture, choose what the material sits on and how it is lit:

- **Sphere**, **Cube**, **Plane** and **Cylinder** are 2 m wide. **Mesh** picks a mesh of your project.
- **Studio** is the same light for every material. **Scene** is the sun and the sky of the open scene.
- **Show** has **Checker**, which puts squares behind the material.

Beside the picture, **Changed only** hides the values that are the same as in `BasedOn`.

### Put images on a material

1. Drop the images into the **Content Browser**.
2. Double-click the material.
3. Set **Color Map**, **Normal Map** and **ORM Map**. Leave the ones you do not have empty.
4. Set **Tiling** to repeat the images across the mesh.

The images use the texture coordinates of the mesh. A mesh without them shows one color of each image. The normal map has its tilt in red and green, with green up. The ORM map has occlusion in red, roughness in green and metalness in blue, and it multiplies `Roughness` and `Metallic`.

### Glass and water

Set **Kind** of a material:

| Kind | What you see |
| --- | --- |
| **Solid** | Hides what lies behind it |
| **Glass** | Shows what lies behind it, tinted by the color. **Opacity** sets how much it hides |
| **Water** | Has waves, and the ground below fades into its color with depth. See [how water looks](Water.md#change-how-it-looks) |

- You see one glass through another. The engine draws the glass whose middle is farthest from the camera first. When two large panes cross, or when a small one is close to a large one, the order can be wrong.
- Behind water, you see glass, but no other water.
- Glass and water cast no shadow.
- Fog covers glass, but the haze of the sky does not.

### Leaves, grass and fences

A leaf or a blade of grass is a flat piece that shows from both sides. A fence is a flat piece with holes. Two values of a material make them:

1. Set **Sides** to **Alike**. Both sides of each triangle then show, and the back gets the same light as the front. Model each blade once, not once for each side: that is half the triangles.
2. If the shape comes from a picture, set it as the **Color Map** and turn on **Cut Out**. Where the alpha of the picture is below half, the surface has holes. Its shadow has them too.

| **Sides** | Use it for |
| --- | --- |
| **Mesh** | Shows the sides that the material in the model file does |
| **Front** | All that is closed, such as a rock |
| **Both** | Cloth and paper. Each side gets the light that falls on it |
| **Alike** | Leaves and grass |

Real triangles for each blade draw faster than large cut-out pictures. The engine draws fewer and larger leaves [far away](Selene.md#leaves-and-grass), so a wood stays full.

### Draw a grid on a mesh

Set `Square` in a material file to draw squares on every mesh that uses it. You can then read sizes from the picture: with `Square = 100.0`, a wall of 3 m has three squares.

The squares lie along the axes of the mesh and start at a corner of its box. When you scale the mesh, it gets more squares, not larger ones. Near the camera, each square shows ten smaller ones.

The values are in [Material file](#material-file).

### Make a material from nodes

A **material graph** works out the look of a surface from nodes: images, colors, noise and math. Use one when the values of a material are not enough, such as for moss that grows only where a wall faces up.

Open a material and select **Graph** at the top of its tab. This makes a graph that looks as the material did, and sets `Graph` to it. What reaches the node **Surface** is what shows. [Materials](../Toolkit/Materials.md) shows it with pictures.

The graph takes the place of the color, the images, the light and the grid of that material.

Many materials can share one graph and still look different. Give a **Number**, **Color**, **Image** or **Normal Image** node a `Name`, and each material can change it in its `Values`:

```toml
[Material]
Graph = "25983b3d-b25d-5931-a3f2-47e7f325e7cb"
Values = [{ Name = "Paint", Kind = "Color", Color = "#A8342AFF" }, { Name = "Rust", Number = 0.35 }]
```

A number, a color or an image that changes shows at once. New nodes and links need a new shader, which takes a few seconds: until it is ready, the surface keeps its last look. The engine keeps the shader in `Intermediate/Cooked`, so the next start does not wait for it.

A game that you [share](../Guides/11-SharingAGame.md) has no shader compiler, so its shaders are made as you share it. If a graph has a problem, sharing stops and says which one.

| Nodes | What they give |
|---|---|
| **Surface** | Nothing: it takes the color, the metalness, the roughness, the normal, the glow, the opacity and the occlusion |
| **Number**, **Color** | A value |
| **Scene Value** | A value that the scene has once for all materials. See [Change all materials of a scene at once](../Toolkit/Materials.md#change-all-materials-of-a-scene-at-once) |
| **Image** | The color of an image at a place, and each of its four channels. Turn on **Holds Numbers** for an image that is not a picture, such as a mask |
| **Normal Image** | The bumps of a normal map |
| **Texture Place**, **World Place** | A place on the texture of the mesh, or in the world in cm |
| **Facing**, **Distance to the Eye**, **Time** | The way that the surface faces, how far away it is, and the seconds that the world has run |
| **Add**, **Subtract**, **Multiply**, **Divide**, **Power**, **Mix**, **Clamp**, **One Minus**, **Sine**, **Remap**, **Step** | Math with numbers, places and colors |
| **Split**, **Join** | The single numbers of a value, and a value made of single numbers |
| **Set Value**, **Get Value** | A value with a name, which any other place of the graph reads without a link |
| **Code** | What shader code of your own works out. See [Write shader code](../Toolkit/Materials.md#write-shader-code) |
| **Noise**, **Edge Glow** | Soft spots, and a value that grows toward the edges of what you see |

A single number fits every pin that takes more of them. A color and a place in the world both have three numbers, so they fit each other. When two values do not fit, the node says so, and the material shows without its graph until you fix it.

To change something everywhere, such as how wet the world is, use one **Scene Value** and not the values of each material. A new number costs nothing for the materials that read it, so it can change every frame. Only the shadows of holes that follow it are drawn again.

A link to **Opacity** of **Surface** cuts holes: there is a hole where it gets less than half. The shadow has the same holes, also while they move. With **Glass** on, the surface is glass instead, and **Opacity** says how much it hides of what lies behind it: 0 for clear glass, 1 for none.

Holes and glass cost more than a whole surface, as the graph also runs where nothing of the surface is seen. So link **Opacity** only where you need holes, and keep what leads to it small.

A graph works on solid materials and on glass, on meshes and on a terrain without layers. A terrain has no holes from a graph. Solid materials need `r.VisibilityBuffer`, which is on by default.

The Sandbox scene `Materials/MaterialGraph` has two graphs and four materials that use them, and `Materials/GraphHolesAndGlass` has two with holes and one of glass.

### Make the materials of a model

Set them in your 3D editor, and the engine reads them on import:

| Material property | Support |
|---|---|
| Base color, metallic, roughness | Yes |
| Normal map, occlusion map | Yes |
| Emissive color and strength | Yes |
| Alpha mask | Yes |
| Double-sided | Yes. With the custom property `BackAlike` set to `true`, the back gets the light of the front, as for [leaves](#leaves-grass-and-fences) |
| Alpha blend | Yes, as [glass](#glass-and-water), when the alpha of the base color is below 1. When the alpha comes only from an image, the engine draws an alpha mask at 50% |

If a model uses something that the engine cannot draw, the tab of the mesh shows a warning. Double-click the mesh to open its tab.

When you save the model file again, the open scene shows the new version.

### Show different images on copies of a mesh

One mesh can show different images, such as numbers on doors:

1. Put the images in a grid in one texture.
2. In the 3D editor, add a custom property named `Cells` to the material.
   Its value is the number of columns and rows, such as `[4, 2]`.
3. Set `Cell` on each Static Mesh component. Cell 0 is at the top left, and the numbers go across first.

### Let a model sway in the wind

Set how soft the mesh is under **Softness** in its tab, or in your 3D editor. See [Wind](../Toolkit/Wind.md#make-a-plant-soft).

### Use as many triangles as you like

A far mesh does not need all its triangles. [Selene](Selene.md) draws every mesh of the engine, and uses fewer triangles for the parts that are far away. You do nothing for it: make the model as detailed as it should look from close by.

Do not add simpler copies for far away. The engine leaves out the nodes of a model whose names end in `_LOD1` to `_LOD9`, and warns you about them.

The `r.DetailError` setting controls how much error is acceptable, in pixels. The default is 1. A higher value is faster and less exact. A value of 0 always draws the full mesh.

To see how detailed each part is drawn, type `show clusterlevels` in the command bar.

One object can have more or less detail than the others. Add a **Detail Rules** component to it, and choose the rules. See [Detail Rules](DetailRules.md).

### Move a part of a model

Some models have parts that move, such as a wheel or a door:

1. In the 3D editor, name the part `PART_Wheel`.
2. In the editor, add a child entity to the model.
3. Add a Static Mesh component with the same mesh, and set `Part` to `PART_Wheel`.

Now move the child entity to move the part. The command `mesh.addparts` makes a child entity for each part of the selected model.

### Add collision and sockets to a model

The name of a node in the model file tells the engine its purpose:

| Name | Purpose |
|---|---|
| `COL_Box_...`, `COL_Sphere_...`, `COL_Capsule_...`, `COL_Hull_...` | A collision shape. The engine does not draw it |
| `PART_...` | A part that moves |
| `..._LOD1` to `..._LOD9` | A simpler copy for another program. The engine leaves it out |
| An empty node | A socket: a named place to attach things |

Point and spot lights in the model file also become lights in the scene.

### Play the clip of a model

A model file can have bones and clips, such as a character that walks. The engine reads both from a `.glb` file:

1. Add a Static Mesh component with the model.
2. Add a **Clip** component to the same entity.
3. Choose the clip in **Clip**. When it is empty, the first clip of the model plays.

The scene shows the character at **Start Time** while you edit. Press **Play** to see it move. Its shadow, its outline and its box follow the bones.

| Property | Default | Effect |
|---|---|---|
| `Clip` | empty | The name of the clip |
| `Speed` | 1 | How fast it plays. A negative number plays it backward |
| `Loop` | on | Starts again at the end. When off, it stops at the last pose |
| `Playing` | on | When off, the pose stays |
| `Start Time` | 0 s | Where in the clip it starts. Give each character of a crowd a different one |

From code, change the component:

```cpp
#include "World/Clips/Components/CClipComponent.h"

CClipComponent& Player = GetEntity().EditComponent<CClipComponent>();
Player.Clip = "Run";
Player.Time = 0.0f;
```

- One clip plays at a time, and the next one starts at once. For a character that goes from one clip to the next, use an [Animator](Animation.md#characters-with-a-model).
- A corner of the model follows up to eight bones.
- A [layered material](Terrain.md) keeps its place around the entity, so its side images move over a limb that bends.
- An entity that shows only one `Part` of a model does not follow the bones.
- Each character that moves draws its shadow again in every frame. In a large crowd, turn off `Cast Shadows` for the ones far away.

### Put a thing in a hand

A thing can follow a bone or a socket of a model, such as a sword in a hand:

1. Make the sword a child of the character in the **Scene** panel.
2. Add an **Attach to Bone** component to the sword.
3. Choose the bone or the socket in **Bone**.
4. Move and turn the sword until it lies right. Its place is now relative to the bone.

The sword follows the hand in each step of the game, also with its collision, and so do its own children. From code, `Attach` does steps 1 to 3:

```cpp
#include "World/Clips/Libraries/LBoneAttachmentsLibrary.h"

LBoneAttachmentsLibrary::Attach(Sword, "Grip");
```

`LBoneAttachmentsLibrary::FindPlace` gives where a bone is in the space of the character, such as for a spark at the end of a gun.

### Use a camera in 3D

The camera looks along the forward axis of its entity. These properties are for 3D:

| Property | Default | Effect |
|---|---|---|
| `Projection` | Orthographic | `Perspective` makes far things smaller |
| `FieldOfView` | 60° | The vertical angle of view |
| `NearClip` | 10 cm | The camera does not draw things closer than this |
| `Exposure`, `BloomIntensity` | | See [Light and Exposure](Light.md) |

With perspective, there is no maximum distance.

### Change the look of the picture

Each camera's `Exposure` and `BloomIntensity` change how the light turns into colors. For a look of your own, such as fewer colors, big pixels or outlines, a module adds a post process: a shader that changes the finished picture. It can also read how far away each pixel is. [Add a post process from a module](Renderer.md#add-a-post-process-from-a-module) shows how.

### Use many lamps

A scene can have hundreds of point and spot lights. Each pixel reads only the lamps that reach its part of the view, so a lamp costs time only where it shines. A view draws up to 4096 lamps.

What costs time is many lamps in one place:

1. Type `show lights.cells` in the console. The colors show how many lamps reach each part of the picture.
2. Where you see orange or red, decrease the `Range` of the lamps, or use fewer.
3. White means 256 or more lamps in one place. The engine then leaves some out.

Point and spot lights cast no shadows.

### Build a large world

Numbers lose precision far from the origin of the world, and movement starts to shake. The engine can move the origin to the camera:

1. Click an empty place in the viewport. The **Details** panel shows the **World Settings**.
2. Under **Large Worlds**, set `OriginShiftDistance`, such as 200000 cm.

When the camera is farther from the origin than this distance, every entity moves back together. You do not see a change on the screen.

Code that keeps a location must also move it:

```cpp
void BPatrolBehavior::OnOriginShifted(const FVector& Offset)
{
    Target -= Offset;
}
```

To save a location that never changes, use `GetWorld().ToUniverse(Location)`. To read it back, use `FromUniverse`.

For ground that covers kilometers, see [Terrain](Terrain.md).

## Reference

### Static Mesh component

| Property | Default | Effect |
|---|---|---|
| `Mesh` | none | The model file |
| `Material` | none | The material asset that covers the whole mesh. Empty draws the materials of the model |
| `Part` | empty | The part to draw. Empty draws the body |
| `Tint` | white | Multiplies the base color |
| `EmissiveScale` | 1 | Multiplies the emitted light. 0 also turns off the lights in the model |
| `Cell` | 0 | The image to show from a grid |
| `bVisible` | true | Shows or hides the mesh |
| `bCastShadows` | true | Casts a shadow from the sun |
| `bKeepRoundEdges` | false | For a cube with round edges: its scale stretches the middle, and the edges keep their width |

### Material file

| Value | Default | Effect |
|---|---|---|
| `BasedOn` | none | The material that gives every value this file does not have |
| `Color` | white | The color of the surface |
| `Metallic` | 0 | 0 for most surfaces, 1 for bare metal |
| `Roughness` | 0.8 | 0 for a mirror, 1 for chalk |
| `Kind` | `Solid` | `Solid`, `Glass` or `Water`. See [Glass and water](#glass-and-water) |
| `Sides` | `Mesh` | Which sides show: `Mesh`, `Front`, `Both` or `Alike`. See [Leaves, grass and fences](#leaves-grass-and-fences) |
| `bCutOut` | false | Holes where the alpha of `ColorMap` is below half |
| `Opacity` | 0.1 | Glass only: how much it hides of what lies behind it, from 0 to 1 |
| `Water` | | Water only: the clearness, the waves, the flow and the foam. See [how water looks](Water.md#change-how-it-looks) |
| `ColorMap` | none | The image that the color multiplies |
| `NormalMap` | none | The image with the bumps of the surface |
| `NormalStrength` | 1 | How strong the bumps are. 0 is flat |
| `OrmMap` | none | The image with occlusion, roughness and metalness |
| `Tiling` | 1 | How many times the images repeat across the mesh |
| `Emissive` | white | The color of the light it gives off |
| `EmissiveStrength` | 0 | How much light it gives off, in nits. 200 is a screen, 5000 is a lamp |
| `Square` | 0 | How wide a square of the grid on the surface is, in cm. 0 draws no grid |
| `LineColor` | black, half covering | The color of the lines. Its alpha is how much they cover the color of the surface |
| `Graph` | none | A material graph that says how a surface looks, solid or of glass. See [Make a material from nodes](#make-a-material-from-nodes) |
| `Values` | none | What the material changes of the values that have a name in the graph |

In C++, the values are the struct `FMaterial`, and `LMaterialsLibrary` reads and writes the files.

### Settings

| Setting | Default | Effect |
|---|---|---|
| `r.DetailError` | 1 | How far a mesh may stray from its full shape, in pixels. See [Selene](Selene.md) |
| `r.OcclusionCulling` | true | Does not draw meshes that other meshes hide |
| `r.MostClusters` | 16777216 | The most clusters that one view may keep room for, its shadows included |
| `r.VisibilityBuffer` | true | Works out the light of each pixel once, after all meshes are drawn. See [Inside the Renderer](Renderer.md#how-a-pixel-gets-its-light) |
| `r.ShadowCache` | true | Keeps shadows from frame to frame |
| `r.AntiAliasing` | true | [Smooths the edges](AntiAliasing.md) of views with perspective |
| `r.FastClouds` | false | Draws the [clouds](Clouds.md) with fewer steps |
| `r.VSync` | true | Waits for the display between frames |
| `r.MaxFrameRate` | 0 | The most frames in a second. 0 is no limit |

The rendering module registers these settings as the struct `FRenderSettings`, in the `Rendering` section. `MRenderer` reads them as it starts and again after each change.

[Settings and Console](SettingsAndConsole.md) shows how to change a setting.

## Debug

| You see | Cause |
|---|---|
| A black mesh | The scene has no light, or the exposure is wrong |
| A block of the picture is too dark | More than 256 lamps reach that place. See [Use many lamps](#use-many-lamps) |
| No mesh | The mesh is not loaded yet, `bVisible` is off, or `Part` has a name that is not in the file. The log shows a warning for a wrong name |
| A solid mesh that must be transparent | Its alpha comes from an image, which the engine draws as a mask. Give the mesh a material with **Kind** set to Glass |
| A wrong size | The 3D editor did not export in meters, the unit of glTF |

[View Modes](Views.md) shows how to see wireframes, clusters, and more.

## Source

| Type | Responsibility |
|---|---|
| `CStaticMeshComponent` | Puts a mesh on an entity |
| `CDetailRulesComponent` | Names the [rules](DetailRules.md) for its detail |
| `LGltfFileLibrary` | Reads the model files |
| `SRenderAssetsSubsystem` | Loads meshes and textures |
| `AStaticMeshAsset` | A mesh that is ready to draw |

To change how the engine draws, see [Inside the Renderer](Renderer.md).
