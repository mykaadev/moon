# Rendering

The engine draws the world for you: every entity with a **Sprite** is drawn flat on the scene's 2D plane, seen through the active **Camera**. A **Flipbook** animates a sprite by stepping through the frames of a sprite sheet. Game code sets these components up and moves entities; it never issues draw calls for the world.

![Moon Miner: the ship over the base, rocks and debris as sprites, the HUD on top](../Images/Reference-Rendering.png)

## A sprite

```cpp
FSpriteComponent& Sprite = Rock.Add<FSpriteComponent>();
Sprite.Texture = RockTexture;          // a texture's asset id
Sprite.Size = {120.0f, 120.0f};        // centimeters
Sprite.DrawOrder = 10;                 // higher draws on top
```

| Value | Does |
| --- | --- |
| `Texture` | the picture |
| `Size` | how big, in centimeters: X along the entity's facing, Y across it |
| `Tint` | multiplies the picture's colors; its alpha fades it |
| `DrawOrder` | higher numbers draw on top |
| `bVisible` | hides it without removing it |
| `RegionPosition`, `RegionSize` | draw only part of the texture, in pixels; a flipbook sets them |

Sprites with the same draw order draw in a fixed order. In **World Settings → Rendering**, *Sprite Sort* can also put sprites lower on the screen on top, as in a top-down role-playing game.

Movement looks smooth at any frame rate: the game steps 60 times a second, and each frame draws entities part of the way between their last two places. To jump somewhere without sliding there, set `bTeleport` on the entity's Transform; the entities under it jump with it, and the physics sets its body there instead of sweeping it.

## Flipbooks

A `.flipbook` file names a sprite sheet and how to cut it into frames:

```toml
[Flipbook]
Texture = "4fed83b2-901b-4cd0-9088-8c6d2f76e4c6"   # FlameSheet.png
FrameSize = [64.0, 64.0]
Columns = 4
FrameCount = 4
FramesPerSecond = 18.0
bLoop = true
```

Give an entity a Sprite and a **Flipbook** component that names the file. Each frame the flipbook sets the sprite's texture and region. `Speed` scales its rate, and `bPlaying = false` holds the current frame. Flipbooks run on game time, so they pause with the game, and they also play in the editor while you edit.

## Cameras

```
         ViewSize = 1500 cm
     ┌─────────────────────────┐
     │                         │   the shorter side of the window
     │          Camera         │   shows ViewSize centimeters
     │                         │
     └─────────────────────────┘
```

The engine draws from the active camera with the highest `Priority`. `ViewSize` is how much of the world fits across the shorter side of the window, so zooming is changing one number. Move the camera by moving its entity, usually in a `Late` behavior, after everything else has moved.

The **scene's plane** decides which way is up. In World Settings, *Plane* is **TopDown** (the world's XY plane, seen from above) or **Side** (the YZ plane, seen from the front, for platformers). `FScenePlane::Of(World)` turns world places into 2D positions and back, so the same code works on both.

To turn a point of the picture, in pixels, into a place in the world, ask the renderer's camera view:

```cpp
MRenderer& Renderer = Application.GetRenderer();
const FVector2 Place = Renderer.GetCamera().ScreenToPlane(PixelPoint, Renderer.GetOutputSize());
```

To draw more than sprites, such as a starfield behind the world or rings around things, override your game's `OnRenderBackground` or `OnRender`; both get the renderer with the world's camera set.

The game window and the editor's play view draw a game the same way, with one call: the meshes, then `OnRenderBackground`, the sprites, `OnRender`, then the debug shapes. A tool that shows a game in a picture of its own calls it too:

```cpp
FGameDrawOptions Options;
Options.Alpha = Application.GetFixedStepAlpha();   // blend between fixed steps
Options.PictureSize = Pixels;
Options.bEmptyCamera = true;                       // the picture is shared with other views
const FRenderFrame Frame = FGameDrawing::Draw(Game, World, Debug, Renderer, WorldRenderer, Options, Frozen);
```

The renderer's camera is the flat 2D view. A HUD needs the view the picture was really seen through, perspective included: `OnDrawUI` gets it, in the canvas's points, blended between steps like the picture ([Game UI](GameUI.md#following-the-world)). It is unset when the world has no camera:

```cpp
if (View.IsSet())
{
    const FCameraPoint Bay = View->Project(BayLocation, Canvas.GetSize());   // Depth > 0 in front
}
```

## Debug drawing

Debug shapes draw over the sprites in Debug and Development builds. Code adds them to a category, and they show only while that category is on:

```cpp
if (MDebugDraw* const Debug = GetWorld().GetSubsystem<MDebugDraw>())
{
    Debug->Circle("ai.sight", Location, SightRadius);
    Debug->Text("ai.sight", Location, "searching", 2.0f);
}
```

`Line3D` and `Point3D` draw in a 3D scene, seen through its camera, some pixels wide; they hide behind its surfaces unless `bOnTop` is true. When the frame has a 3D scene, as in the editor, lines, circles and boxes become 3D lines on the scene's plane, drawn on top; without one they are drawn in 2D. The physics shapes (`show colliders`) are added by the application after the frame is built, so the renderer depends on no physics module. Lines, circles, boxes, points and texts last until the next fixed step, or for the seconds given, counted in game time, so a paused game keeps them. Texts stay the same size at any zoom. Switch categories with the console's `show` (`show colliders`, `show all`, `show none`), or in the viewport's **Show** menu in the editor. The physics adds `colliders`, `bodies`, `triggers`, `contacts` and `velocities`.

Sprites draw as they are in the view modes of the scene's meshes; in **Wireframe** the editor's viewport draws each sprite's outline. **Complexity** (`show complexity`) counts the layers each pixel drew, meshes, sprites and the game's own 2D drawing alike, on black: each layer adds the same dark red, so one layer is dark red, four red, eight orange, sixteen yellow and sixty-four white. The legend shows the counts. Meshes count every layer, hidden or not, with no depth test, so the picture is the same each frame whatever the draw order. Debug shapes draw over it as usual. **Draws** (`show draws`) gives each GPU draw a color of its own, so sprites that batch together share one. [Inside the Views](Views.md) shows how each mode draws.

## On the GPU

Drawing goes through Vulkan 1.3, so the engine needs a graphics card and driver with Vulkan 1.3, bindless textures, anisotropic filtering and BC texture compression, as every desktop GPU has; without them it stops at start with "No GPU here can run Vulkan 1.3 with …". Each frame, the renderer gathers every sprite, shape and line into a few batches ([how](Renderer.md#2d)), draws them into the frame and into any render targets, draws the UI over the frame, and copies it to the window. The CPU prepares the next frame while the GPU draws the last one. Each image and buffer remembers how it was last used, and the next pass that uses it waits for that use alone, so passes that do not depend on each other overlap on the GPU.

Shaders are written in Slang and live in `Engine/Source/Engine/Rendering/Shaders/`. The build compiles them into the programs. In Debug and Development builds, a running program also watches that folder: save a changed shader and it is compiled again and used from the next frame, with the compiler's message in the log if it fails.

Shared code goes in a module, a `.slang` file with no entry points, that shaders `import`. `Common.slang` holds the texture arrays (`Textures`, `WrappedTextures`, `DepthMaps`), the view's exposure and `ExposureCalibration`, `Luminance`, `MiddleGray`, `Transform` and the screen-covering triangle; `Instance.slang` the placed meshes, sections and materials; `Lighting.slang` the scene's lighting: a shader fills an `FSurface` and calls `ShadeSurface`. Saving a module compiles every shader beside it that imports it, directly or through another module.

```slang
import Lighting;

FSurface Surface;
Surface.Position = Input.WorldPosition;
Surface.Normal = Normal;
// ...base color, metallic, roughness, occlusion, emissive
return float4(ShadeSurface(Surface, Draw.Scene) * Draw.Exposure.Exposure, 1.0);
```

The C++ structs that fill GPU memory are checked against the shaders while building: a field at a different offset than the shader's, or a field one side lacks, stops the build at a `static_assert`. Fields named `Unused…` are padding and are skipped.

Start a program with `-Validation` to have the Vulkan validation layer check every GPU call and write what it finds to the log; Debug builds always do. The layer comes with the Vulkan SDK, or the `vulkan-validation-layers` package on Linux.

## Next

[Guide 3](../Guides/03-AddingContent.md) adds a picture and puts it in a scene as a sprite. [Inside the Renderer](Renderer.md) shows how a frame is drawn.
