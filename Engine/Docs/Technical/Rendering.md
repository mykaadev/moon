# 2D Rendering

In `moon`, a 2D scene is made of sprites on a flat plane, seen through a camera.
You add components to entities, and the engine draws them.
This page shows how to draw sprites, play animations, move the camera, and write text on the screen.

![A 2D game: a ship and ore near a space station](Images/Reference-Rendering.png)

## Show a sprite

1. Put a `.png` file in the `Content` folder of your project.
2. Drag the texture from the Content Browser into the viewport.

The editor creates an entity with a Sprite component. One pixel of the texture becomes one centimeter in the world.

You can do the same in a C++ behavior. `ShipTexture` is the asset id of the texture:

```cpp
MEntity Ship = GetWorld().CreateEntity("Ship");
Ship.AddComponent<FTransformComponent>().Local.Location = FVector(0.0f, 200.0f, 0.0f);
FSpriteComponent Sprite;
Sprite.Texture = ShipTexture;
Sprite.Size = FVector2(125.0f, 125.0f);
Sprite.DrawOrder = 30;
Ship.AddComponent(Sprite);
```

The scene also needs a camera. Right-click in the viewport and select **Place Here > Camera**.

## Common tasks

### Change a sprite in code

Read a component with `GetComponent`, and change it with `EditComponent`:

```cpp
Ship.EditComponent<FSpriteComponent>().Tint = FColor::FromHex(0xF0AC46);
Ship.EditComponent<FSpriteComponent>().bVisible = false;
```

### Choose which sprite is on top

Set `DrawOrder`. A sprite with a higher number covers a sprite with a lower number.

In a top-down game, a character must often cover the things behind it. Click an empty place so that nothing is selected. The **Details** panel then shows the **World Settings**. Set
`SpriteSort` to `DrawOrderThenHeight`. Sprites with the same `DrawOrder` then sort by height on the screen, with the lower one on top.

The depth of an entity does not change the order.

### Draw one part of a texture

Set `RegionPosition` and `RegionSize` on the sprite, in pixels from the top left corner of the texture.
A `RegionSize` of zero draws the whole texture.

### Play an animation

A flipbook plays the frames of one image in order.

1. Make an image with all the frames in a grid. `moon` reads them from left to right, then from top to bottom.
2. Create a `.flipbook` file that describes the grid:

   ```toml
   [Flipbook]
   Texture = "4fed83b2-901b-4cd0-9088-8c6d2f76e4c6"
   FrameSize = [64.0, 64.0]
   Columns = 4
   FrameCount = 4
   FramesPerSecond = 18.0
   ```

3. Drag the flipbook into the viewport.

`Texture` is the asset id of the image. The new entity has a Sprite and a Flipbook component, because a flipbook always plays on the sprite of its own entity.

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
void MMyGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& View)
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

### Draw a background

Override `OnRenderBackground` to draw behind all sprites, and `OnRender` to draw over them. Both give you an `MRenderer`:

```cpp
void MMyGame::OnRenderBackground(MRenderer& Renderer)
{
    Renderer.DrawWorldCircle(FVector2(0.0f, 0.0f), 500.0f, FColor::FromHex(0x202632));
}
```

`DrawSprite`, `DrawWorldLine`, and `DrawWorldCircle` use world positions on the 2D plane.
`FillRect`, `DrawTexture`, and `DrawLine` use screen pixels from the top left corner.

### Draw debug shapes

Debug shapes show what your code does, such as the path of an enemy. First, get `MDebugDraw` and add a category:

```cpp
if (MDebugDraw* const Debug = World.FindSubsystem<MDebugDraw>())
{
    Debug->AddCategory(FDebugCategory("ai.paths", "AI Paths", "My Game", FColor::FromHex(0xF0AC46)));
}
```

Then draw in each fixed step:

```cpp
if (MDebugDraw* const Debug = World.FindSubsystem<MDebugDraw>())
{
    Debug->Line("ai.paths", EnemyLocation, TargetLocation);
    Debug->Circle("ai.paths", TargetLocation, 50.0f);
}
```

A category is off at the start. To see it, type `show ai.paths` in the console, or turn on **AI Paths** in the **Show** menu of the viewport.

A shape stays until the next fixed step. To keep it longer, give a number of seconds as the last argument.
A mode with `BarOrder` above 0 is also a button on the viewport's bar. Categories with `bCollision` switch together with the viewport's **Collision** toggle.
A subsystem that shows its data in each frame, such as the colliders of the physics, overrides `AddDebugShapes(World, Debug, Alpha, Out)` instead. Each frame of the game and of the editor's viewport calls it, and draws the shapes that gameplay asked for on top. Shipping builds skip it.
In a Shipping build `MDebugDraw` is there but empty: it has no categories and keeps no shapes. `FindSubsystem<MDebugDraw>` can still return null in a world without a session, so check the pointer.

## Reference

### Sprite component

| Property | Default | Effect |
|---|---|---|
| `Texture` | none | The image |
| `Size` | 100 × 100 cm | The size in the world. The scale of the entity multiplies it |
| `Tint` | white | The color that multiplies the image |
| `DrawOrder` | 0 | Higher numbers are on top |
| `bVisible` | true | Shows or hides the sprite |
| `RegionPosition` | 0, 0 px | The top left corner of the part to draw |
| `RegionSize` | 0, 0 px | The size of the part to draw. Zero draws all of the texture |

### Flipbook component

| Property | Default | Effect |
|---|---|---|
| `Flipbook` | none | The `.flipbook` file to play |
| `Speed` | 1 | 2 plays it at double speed |
| `bPlaying` | true | Plays or pauses |

### Flipbook file

| Property | Default | Effect |
|---|---|---|
| `Texture` | none | The image with the frames |
| `FrameSize` | 64 × 64 px | The size of one frame |
| `Columns` | 1 | The number of frames in a row |
| `FirstFrame` | 0 | The first frame to play |
| `FrameCount` | 1 | The number of frames to play |
| `FramesPerSecond` | 12 | The speed |
| `bLoop` | true | Starts again after the last frame |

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
| `Plane` | `TopDown` | `TopDown` puts sprites on the ground. `Side` puts them on a vertical plane |
| `Background` | `#111317` | The color behind everything |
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

The engine sends neighbors in the draw order to the GPU together when they have the same texture. If you draw thousands of sprites, put many images into one texture.

## Debug

If a sprite does not appear, check these things:

- The scene has an active camera that looks at the sprite.
- `bVisible` is on, and `Texture` is set.
- No sprite with a higher `DrawOrder` covers it.

## Limits

- Sprites do not react to light or exposure.
- Sprites are always in front of 3D meshes.

## Source

| Type | Responsibility |
|---|---|
| `FSpriteComponent`, `FFlipbookComponent`, `FCameraComponent` | The components you add |
| `MFlipbooks` | Plays the flipbooks |
| `FScenePlane` | Converts between the 2D plane and the world |
| `MDebugDraw` | Keeps the debug shapes |
| `MRenderer` | Draws |

The renderer is in `Engine/Source/Engine/Rendering`. The components are in `Engine/Source/Engine/World`.
