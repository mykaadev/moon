# 2D Rendering

In `moon`, a 2D scene is made of sprites on a flat plane, seen through a camera.
You add components to entities, and the engine draws them.
This page shows how to draw sprites, play animations, move the camera, and write text on the screen.

![A 2D game: a ship among coins, with the score in the corner](Images/Reference-Rendering.png)

## Show a sprite

1. Put a `.png` file in the `Content` folder of your project.
2. Drag the texture from the Content Browser into the viewport.

The editor creates an entity with a Sprite component. One pixel of the texture becomes one centimeter in the world.

You can do the same in a C++ behavior. `ShipTexture` is the asset id of the texture:

```cpp
FEntity Ship = GetWorld().CreateEntity("Ship");
Ship.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 200.0f, 0.0f);
CSpriteComponent Sprite;
Sprite.Texture = ShipTexture;
Sprite.Size = FVector2(125.0f, 125.0f);
Sprite.DrawOrder = 30;
Ship.AddComponent(Sprite);
```

The scene also needs a camera. Right-click in the viewport and select **Place Here > Camera**.

## Make the scene a 2D scene

Click an empty place in the viewport, and turn on **2D Scene** in the **World Settings**. Effects then stay on the plane of the scene, hit 2D colliders and are drawn among the sprites. **Plane** says how one looks at the scene: from above, or from the side.

In code, `FScenePlane::Of(World)` gives the plane, and its `bFlat` is true in a 2D scene.

## Common tasks

### Change a sprite in code

Read a component with `GetComponent`, and change it with `EditComponent`:

```cpp
Ship.EditComponent<CSpriteComponent>().Tint = FColor::FromHex(0xF0AC46);
Ship.EditComponent<CSpriteComponent>().bVisible = false;
```

### Choose which sprite is on top

Set `DrawOrder`. A sprite with a higher number covers a sprite with a lower number. For the ground or the walls of a level, use one [tile layer](Tiles.md) and not many sprites.

In a top-down game, a character must often cover the things behind it. Click an empty place so that nothing is selected. The **Details** panel then shows the **World Settings**. Set
`SpriteSort` to `DrawOrderThenHeight`. Sprites with the same `DrawOrder` then sort by height on the screen, with the lower one on top.

Something that belongs to a character, such as a hat or a weapon, is a child entity with its own sprite. Turn on `bWithParent` for it, and both are drawn as one: what covers the character also covers the hat. Its `DrawOrder` then counts only among them. `1` is in front of the parent and `-1` is behind it.

[Water](Water.md#put-water-in-a-2d-scene) lies among the sprites in the same way: it covers those of its `DrawOrder` and of lower ones.

The depth of an entity does not change the order.

### Cut a texture into pieces

One image can hold many sprites, such as all the poses of a character.

1. Double-click the texture in the **Content Browser**.
2. Set **Cell Size** in the **Grid** section, and press **Slice Picture**.
3. Click a piece to change its name or its pivot. The table below the picture lists all of them.

| Way to cut | Use it for |
| --- | --- |
| **Grid** | Pieces of one size, in rows |
| **Auto** | Pieces of any size with empty space between them |
| **By Hand** | One more piece: drag a box on the picture |

The wheel zooms, a middle-drag moves the picture, and `F` fits it. `Shift` with a click chooses a range, and `Ctrl` with a click adds one.

A sprite keeps the name of its piece, and a new cut keeps the names. So you can cut again and lose nothing.

### Draw one piece of a texture

Choose the pieces and press **Place in Scene**, or set **Piece** on a sprite. In code, use the name:

```cpp
Ship.EditComponent<CSpriteComponent>().Piece = "Ship_Damaged";
```

An empty `Piece` draws the whole texture. The **Pivot** of a piece is the point that sits at the entity. Use the bottom for a character, so that its feet stay on the ground.

### Play an animation

A flipbook shows pieces of one texture in turn.

1. Cut the texture into pieces.
2. Choose the pieces of the animation, and press **Create Flipbook**. It opens in its own tab and plays.
3. Drag the flipbook from the **Content Browser** into the viewport.

The new entity has a Sprite and a Flipbook component, because a flipbook plays on the sprite of its own entity. **Size From Piece** is on, so frames of different sizes keep their shape.

To let the same frames face the other way, turn on **Mirror**:

```cpp
Hero.EditComponent<CSpriteComponent>().bMirror = Velocity.X < 0.0f;
```

To change the frames, their order and how long each one shows, refer to [Flipbook Editor](../Toolkit/FlipbookEditor.md). To give a character several animations, refer to [Animation Sets](../Toolkit/AnimationSets.md).

### Hear when a frame starts

Give the frame an **Event**, such as `Footstep`. Then listen for it in a behavior of the same entity:

```cpp
#include "World/Flipbooks/Types/FFlipbookEvents.h"

void BHeroBehavior::OnSetup()
{
    GetEntity().FindOrAddComponent<FFlipbookEvents>().OnFrameEvent.Add(this, &BHeroBehavior::OnFrameEvent);
}

void BHeroBehavior::OnFrameEvent(const FString& Event)
{
    if (Event == "Footstep")
    {
        PlayStepSound();
    }
}
```

### Control the camera

A scene can have many cameras. The game uses the active camera with the highest `Priority`. Give two active cameras different priorities, because the order of a scene does not decide between equal ones.

To show more of the world, increase `ViewSize`. To go to a different camera, call `SetViewCamera`:

```cpp
GetWorld().SetViewCamera(BossCamera);
```

To follow the player, set the location of the camera each frame.

### Write text on the screen

Your game class can override `OnDrawUI`. It draws over the world each frame:

```cpp
#include "Rendering/Types/FCameraView.h"
#include "UI/Widgets/WUICanvasWidget.h"

void MMyGame::OnDrawUI(const WUICanvasWidget& Canvas, const TOptional<FCameraView>& View)
{
    Canvas.Text(FVector2(20.0f, 20.0f), "Score 1200", FColor::White());
}
```

To put a label above a place in the world, ask the view where that place is on the screen:

```cpp
if (View.IsSet())
{
    const FCameraPoint Point = View->Project(ShipLocation, Canvas.GetSize());
    if (Point.Depth > 0.0f)
    {
        Canvas.Text(Point.Screen, "Ship", FColor::White());
    }
}
```

`Depth` is positive when the place is in front of the camera.

To do the opposite in a 2D game, `ScreenToPlane` gives the place under a point of the screen, such as under the mouse:

```cpp
if (View.IsSet() && View->bOrthographic)
{
    const FVector2 Place = View->ScreenToPlane(Canvas.GetMousePosition(), Canvas.GetSize());
}
```

`X` of the result goes to the right of the picture, and `Y` goes up, both in centimeters. In a 3D game, use `GetRayStart` and `GetRayDirection` of the view, and cast a ray.

### Light the sprites

In a 2D scene, the lights of the scene light its sprites. A scene without lights shows each sprite as its texture is.

![A street at night in 2D: a lamp, a flashlight and a fire light the wall, and the crates cast shadows](../Images/Street2D.jpg)

1. Turn on **2D Scene** in the **World Settings**.
2. Right-click in the viewport and select **Place Here > Point Light**. All but its surroundings is dark now.
3. Add a **Sky Light** for the light that is everywhere. A **Luminance** of 1 is a dim evening, and 5000 a clear day.
4. Set how bright the camera shows it: turn off **Automatic** in the **Exposure** of the camera, and set **Exposure Value**. 5 suits a lit street at night, and 15 a sunny day. While it is automatic, it follows what the camera sees.

A **Point Light** shines all around, such as a lamp or a fire. A **Spot Light** shines as a cone, the way its entity faces, such as a flashlight or a lamp above a door. A **Sky Light** and a **Directional Light** light everything alike.

What has a [Collider 2D](Physics2D.md) casts a shadow. It is lit itself, and the shadow starts behind it. A light inside a collider shines out of it, so a character can carry a lamp.

Open **In 2D Scenes** of the light to change how it shines:

| Property | Default | Effect |
| --- | --- | --- |
| `bCastShadows` | true | What is solid casts shadows in its light |
| `Size` | 20 cm | How wide the lamp is. A wider one has softer shadows |
| `Height` | 50 cm | How far in front of the scene it hangs. A greater height gives a wider and more even light |

Turn off `bLit` of a sprite that shines by itself, such as a window or a sign. Particles are lit when **Lit** is on in the look of their emitter.

#### Give a sprite bumps

With a normal map, the lights shade each side of what a sprite shows, so that a flat picture looks round.

![Stone balls around a lamp, each bright on the side of the lamp, and one between a red and a blue lamp](../Images/Bumps2D.jpg)

1. Add the normal map to the project as a texture. It has the same layout as the picture: each pixel holds the bump of the pixel in the same place. Its green points up, as in OpenGL.
2. Open the texture of the sprite, and pick the map in **Normal Map**.

All that draws with this texture has the bumps now, such as each piece, each frame of a flipbook, lit particles and the tiles of a [tile layer](Tiles.md). They turn with the sprite and swap sides with `bMirror`.

- The side toward a lamp gets more light than a flat sprite, and the side away from it less or none. What faces you is as bright as before.
- The **Height** of a light also says how much of its light comes from the side. A low lamp shows bumps more.
- A **Directional Light** shades bumps from its direction. A **Sky Light** lights all sides alike.
- For pixel art, turn on **Sharp Pixels** in the import settings of the normal map too.

Type `show lights` to see how far each light reaches, and `show normals` to see the bumps alone.

### Draw a background

Override `OnRenderBackground` to draw behind all sprites, and `OnRender` to draw over them. Both give you an `MRenderer`:

```cpp
#include "Rendering/Objects/MRenderer.h"

void MMyGame::OnRenderBackground(MRenderer& Renderer)
{
    Renderer.DrawWorldCircle(FVector2(0.0f, 0.0f), 500.0f, FColor::FromHex(0x202632));
}
```

In `OnRender`, `Renderer.ProjectToScreen(Point)` gives the pixel where a place in the world shows. It has no value when the place is behind the camera:

```cpp
void MMyGame::OnRender(MRenderer& Renderer)
{
    if (const TOptional<FVector2> Pixel = Renderer.ProjectToScreen(ShipLocation))
    {
        Renderer.FillRect(*Pixel, FVector2(8.0f, 8.0f), FColor::White());
    }
}
```

`DrawSprite`, `DrawWorldLine`, and `DrawWorldCircle` use world positions on the 2D plane.
`FillRect`, `DrawTexture`, and `DrawLine` use screen pixels from the top left corner.

### Draw debug shapes

Debug shapes show what your code does, such as the path of an enemy. `LDrawDebugLibrary` draws them from anywhere, with one call and no setup:

```cpp
#include "World/Debug/Libraries/LDrawDebugLibrary.h"

LDrawDebugLibrary::Arrow(World, EnemyLocation, TargetLocation);
LDrawDebugLibrary::Sphere(World, TargetLocation, 50.0f, FColor::Red());
LDrawDebugLibrary::Text(World, EnemyLocation, "Enemy 12");
```

| Call | Draws |
|---|---|
| `Line`, `Arrow` | A line or an arrow from one place to another |
| `Point` | A dot |
| `Trace` | A trace, such as a ray: the way to its hit, a dot and the direction of the surface there, and the rest of the way faint |
| `Circle`, `Sphere`, `Box`, `Capsule` | The outline of a shape |
| `Text` | Words, the same size at any distance |
| `Line2D`, `Circle2D`, `Box2D` | The same on the plane of a 2D game |

A shape stays until the next fixed step, so call it in each step. In a Shipping build the calls do nothing.

The last argument is the style. It can be a color, a color with the seconds that the shape stays for, or an `FDebugStyle` in which you set only what you want to change:

```cpp
LDrawDebugLibrary::Line(World, From, To, FDebugStyle(FColor::Green(), 2.0f));

FDebugStyle Style;
Style.Thickness = 5.0f;
Style.bOnTop = true;
LDrawDebugLibrary::Arrow(World, From, To, Style);
```

| Property | Default | Effect |
|---|---|---|
| `Color` | one for each kind of shape | The color of the shape. A color with alpha is see-through |
| `Seconds` | 0 | How long the shape stays, in game time. 0 keeps it until the next fixed step |
| `Category` | none | Shows the shape only while this category is on |
| `Thickness` | 2.5, for an arrow 3.5 | How wide the lines are, in pixels |
| `Head` | 4.3 long, 4.6 wide, 0.3 round | The head of an arrow, as many times the width of its line. A length of 0 draws no head |
| `PointSize` | 10 | How large a dot is, in pixels |
| `Segments` | 48 | How many straight pieces a circle in 3D has |
| `NormalLength` | 40 | How long the arrow at the hit of a trace is, in centimeters |
| `RestOpacity` | 0.33 | How much shows of the way that a trace did not reach |
| `bOnTop` | false | Shows a 3D shape through walls. In a 2D scene, all shapes are over the sprites |

#### Switch shapes on and off

To switch your shapes on and off while the game runs, add a category once, and give its name to the style:

```cpp
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

if (SDebugDrawSubsystem* const Debug = World.FindSubsystem<SDebugDrawSubsystem>())
{
    Debug->AddCategory(FDebugCategory("ai.paths", "AI Paths", "My Game", FColor::FromHex(0xF0AC46)));
}

FDebugStyle Style;
Style.Category = "ai.paths";
LDrawDebugLibrary::Line(World, EnemyLocation, TargetLocation, Style);
```

A category is off at the start. To see it, type `show ai.paths` in the command bar, or turn on **AI Paths** in the **Show** menu of the viewport. Its shapes have its color. Categories with `bCollision` switch together with the viewport's **Collision** toggle.

A subsystem that shows its data in each frame, such as the colliders of the physics, overrides `AddDebugShapes(World, Debug, Alpha, Out)` instead. For an entity without a mesh or a sprite, `FindBounds(Entity, OutMin, OutMax)` gives the box around it, so that `F` in the editor can show it. Each frame of the game and of the editor's viewport calls `AddDebugShapes`, and draws the shapes of `LDrawDebugLibrary` on top. Shipping builds skip it. `LDebugLinesLibrary` builds the shapes for `Out`.

#### From a shader

Some things are only known on the GPU, such as where the ground is in the picture. In the renderer, a compute shader can add lines and arrows to the same drawing:

1. In the shader, write `import DebugDraw;` and call `AddDebugLine` or `AddDebugArrow`. Places are relative to the eye.
2. In C++, give the shader the address from `LVulkanShapesLibrary::OpenShaderShapes`. Ask for it only while the overlay is on, so that it costs nothing while it is off.
3. Run the shader in `MVulkanScene::RecordLit`, before `LVulkanShapesLibrary::CloseShaderShapes`.

A view has room for 65536 lines and arrows in a frame. What finds no room is not drawn. **Wind Arrows** in `WindView.slang` is an example.

## Reference

### Sprite component

| Property | Default | Effect |
|---|---|---|
| `Texture` | none | The image |
| `Piece` | none | The piece of the image, by name. Empty draws all of it |
| `Size` | 100 × 100 cm | The size in the world. The scale of the entity multiplies it |
| `bSizeFromPiece` | false | The size follows the piece: its pixels times **Size of a Pixel** of the texture. A flipbook then keeps the shape of each frame |
| `Offset` | 0, 0 | Moves the image away from the entity, in centimeters: right and up |
| `bMirror` | false | Shows the image the other way around, left to right, around the pivot of its piece |
| `Tint` | white | The color that multiplies the image |
| `DrawOrder` | 0 | Higher numbers are on top |
| `bWithParent` | false | Is drawn as one with the sprite of its parent. `DrawOrder` then counts only among them |
| `bVisible` | true | Shows or hides the sprite |
| `bLit` | true | The lights of a 2D scene light it. Turn it off for what shines by itself |

### Flipbook component

| Property | Default | Effect |
|---|---|---|
| `Flipbook` | none | The flipbook asset to play |
| `Speed` | 1 | 2 plays it at double speed |
| `bPlaying` | true | Plays or pauses |

### Flipbook file

| Property | Default | Effect |
|---|---|---|
| `Texture` | none | The image that is cut into pieces |
| `FramesPerSecond` | 12 | The speed |
| `Play` | `Forward` | `Forward`, `Reverse`, or `PingPong` for forward and back |
| `bLoop` | true | Starts again after the last frame |
| `Frames` | none | The frames: a `Piece`, a `Length` of 1 or more, and an `Event` |

### Camera component

| Property | Default | Effect |
|---|---|---|
| `ViewSize` | 1000 cm | The size of the world on the shorter side of the screen |
| `Priority` | 0 | The highest active camera wins |
| `bActive` | true | The game can use this camera |
| `Projection` | Orthographic | Use Orthographic for 2D |

The other camera properties are for 3D. See [3D Rendering](Rendering3D.md).

### World Settings

| Property | Default | Effect |
|---|---|---|
| `bFlat` | false | **2D Scene**: all of the scene happens on its plane |
| `Plane` | `TopDown` | `TopDown` puts sprites on the ground. `Side` puts them on a vertical plane |
| `Gravity` | `(0, 0, -980)` | What pulls bodies, characters, cloth and particles, in centimeters per second squared |
| `Background` | `#111317` | The color behind everything |
| `Values` | none | **Scene Values**: numbers, colors and vectors that all materials of the scene can read. See [Materials](../Toolkit/Materials.md#change-all-materials-of-a-scene-at-once) |
| `SpriteSort` | `DrawOrder` | How sprites sort |

## How it works

The game draws each frame in this order:

1. The background color.
2. The 3D meshes.
3. `OnRenderBackground`.
4. The sprites.
5. `OnRender`.
6. The debug shapes.
7. `OnDrawUI`.

The textures load in the background. A sprite appears when its texture is ready.

The engine draws the sprites with very few draw calls, also when their textures differ. It prepares neighbors in the draw order together when they have the same texture. If you draw thousands of sprites, put many images into one texture to save work on the CPU.

## Debug

If a sprite does not appear, check these things:

- The scene has an active camera that looks at the sprite.
- `bVisible` is on, and `Texture` is set.
- No sprite with a higher `DrawOrder` covers it.

## Limits

- Lights light sprites in a 2D scene only. In a 3D scene, sprites show as they are.
- Colliders cast shadows, and sprites do not.
- The sun and the sky of a 2D scene cast no shadows.
- For a look of your own over all sprites, such as fewer colors or big pixels, [add a post process from a module](Renderer.md#add-a-post-process-from-a-module).
- Sprites are always in front of 3D meshes.

## Source

| Type | Responsibility |
|---|---|
| `CSpriteComponent`, `CFlipbookComponent`, `CCameraComponent` | The components you add |
| `FFlipbookEvents` | Tells your code when a frame with an event starts |
| `SFlipbooksSubsystem` | Plays the flipbooks |
| `SSpriteSheetsSubsystem` | Finds the pieces of a texture by name |
| `FScenePlane` | Converts between the 2D plane and the world |
| `LDrawDebugLibrary` | Draws debug shapes |
| `SDebugDrawSubsystem` | Keeps the debug shapes and their categories |
| `FDebugStyle` | How a debug shape looks |
| `LDebugLinesLibrary` | Builds the debug shapes of subsystems and of the editor |
| `DebugDraw.slang` | Adds lines and arrows from a shader |
| `MRenderer` | Draws |

The renderer is in `Engine/Source/Engine/Rendering`. The components are in `Engine/Source/Engine/World`.
