# Drawing sprites

<!-- route {"id": "sprites", "family": "picture"} -->

*From a Sprite component to one draw call.*

All 2D drawing of a frame goes into one list of triangles: sprites, lines, and what your game draws itself. The list keeps the order in which things were drawn, and the GPU still gets it in very few draw calls.

## [main() of the game](02-Startup.md#main-of-the-game)

<!-- stop {"id": "main-game"} -->

## [RunGameProgram](02-Startup.md#rungameprogram)

<!-- stop {"id": "run-game"} -->

## [MApplication::Run](02-Startup.md#mapplicationrun)

<!-- stop {"id": "run"} -->

## [RunFrame](02-Startup.md#runframe)

<!-- stop {"id": "frame"} -->

## [RenderFrame](09-OneFrame.md#renderframe)

<!-- stop {"id": "render"} -->

## [LGameDrawingLibrary::Draw](09-OneFrame.md#lgamedrawinglibrarydraw)

<!-- stop {"id": "game-draw"} -->

## [The world as plain data](15-RenderingAMesh.md#the-world-as-plain-data)

<!-- stop {"id": "frame-data"} -->

## Collecting the sprites

<!-- stop {"id": "sprites-gather", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp", "from": "[&Sorted, &FindShape, &FindCenter, &Plane, Alpha, bByHeight, bPoses](FEntity Entity", "to": "Sorted.Add(Entry);", "mark": ["Sprite.bVisible", "FTransform::Blend(", "FindShape(", "LSpriteOrdersLibrary::Make("], "checked": "1c8b9982d883"} -->

Each sprite that is visible and has a texture becomes a small struct with a place, a size, an angle and a color. The place is a blend of the last two fixed steps, so a sprite moves smoothly at any frame rate. If the sprite shows a piece of a texture, the piece gives the part to draw, and the point of the picture that sits on the entity. A sprite that hangs as [cloth](../Technical/Cloth.md) also brings the points that it is bent by.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp)

[`Engine/Docs/Technical/Rendering.md`](../Technical/Rendering.md)

## Which one is on top

<!-- stop {"id": "sprites-order", "file": "Engine/Source/Engine/World/Private/World/Sprites/Libraries/LSpriteOrdersLibrary.cpp", "from": "bool LSpriteOrdersLibrary::IsDrawnBefore(", "to": null, "mark": ["Left.DrawOrder", "Left.Height", "Left.Texture", "Left.Part", "Left.Number < Right.Number"], "checked": "e9f24551302f"} -->

A sprite has no depth, so the order is the picture. First comes your `DrawOrder`, then, if the World Settings ask for it, the height, so that what stands lower on the screen is in front. Sprites that are still equal are sorted by texture, to put equal textures together. The parts of one character, such as its arms and its weapon, all count as the sprite of their parent up to here. So nothing gets between them, and only then their own order decides. The number of the entity comes last. The sort does not keep the order of equal sprites, so without the number, two sprites at the same place could change their order between frames, and flicker.

[`Engine/Source/Engine/World/Private/World/Sprites/Libraries/LSpriteOrdersLibrary.cpp`](../../Source/Engine/World/Private/World/Sprites/Libraries/LSpriteOrdersLibrary.cpp)

[`Engine/Docs/Technical/Rendering.md`](../Technical/Rendering.md)

## Runs with the same texture

<!-- stop {"id": "sprites-runs", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp", "from": "void MWorldRenderer::DrawSpriteRun(", "to": null, "mark": ["MakeBatches(", "FindTexture(", "AddSprite(", "Renderer.DrawTriangles("], "checked": "59ed5073760d"} -->

When the meshes and the background are drawn, the sprites follow, and in a 2D scene the [water](../Technical/Water.md) and the [effects](../Technical/Effects.md) among them. The sprites are cut into runs that share a texture and are as deep in the [fog](../Technical/Fog.md), and each run is one call to `DrawTriangles`. The angle, the tint and the part of the texture are already in the corners, so sprites that look different still share a run. A texture that is not loaded yet is skipped and requested. Its sprites appear when it is ready, and the frame does not wait.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp)

## One draw for many textures

<!-- stop {"id": "sprites-batch", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MRendererDrawing.cpp", "from": "FDrawBatch& MRenderer::GetBatch(", "to": null, "mark": ["Last.ViewportPosition == Next.ViewportPosition", "return Last;", "return AddBatch("], "checked": "99a7cbec93ac"} -->

Every 2D function asks here for a batch to add its triangles to. It gets the last one again, as long as the viewport, the target, the way of blending, the light and the fog are the same. A new texture does not end a batch, because each corner carries the number of its texture. So a thousand sprites with many textures, and the lines over them, can be one draw. A [tile layer](../Technical/Tiles.md) has a draw of its own, however many tiles it shows, and so has [water](../Technical/Water.md). Type `show draws` in the command bar to see each draw in its own color.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MRendererDrawing.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MRendererDrawing.cpp)

[`Engine/Docs/Technical/Views.md`](../Technical/Views.md)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## The sprite shader

<!-- stop {"id": "sprites-shader", "file": "Engine/Source/Engine/Rendering/Shaders/Sprite.slang", "from": "FVertexOutput VertexMain(FVertexInput Input)", "to": "return Color;", "mark": ["Constants.Scale", "Output.Texture", "Textures[NonUniformResourceIndex(", "LightUp(Color.rgb"], "checked": "7c494b44b5d6"} -->

All textures are in one large array that every shader can read, and the number from the corner picks one. Texture 0 is a single white pixel. A line or a filled rectangle uses it, so white times the color is the color, and shapes need no shader of their own. That is why shapes and sprites can share a draw.

In a 2D scene with lights, the engine first draws all its light into a small picture. With normal maps the picture is as large as the view, and the sides of each bump get their own light. The shader looks up how bright this place is, and lights the color with it. So the number of lights does not matter for the cost of a sprite.

[`Engine/Source/Engine/Rendering/Shaders/Sprite.slang`](../../Source/Engine/Rendering/Shaders/Sprite.slang)

## Text over the world

<!-- stop {"id": "sprites-text", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LDebugShapesLibrary.cpp", "from": "void LDebugShapesLibrary::DrawTexts(", "to": null, "mark": ["View->Project(", "Point.Depth <= 0.0f", "MeasureText(", "Canvas.Text("], "checked": "f47470e441f6"} -->

Text does not go through the sprite list. A canvas adds it to the drawing of the UI, which the GPU draws after the world, so text has the same size at any zoom. This function writes the labels of the debug shapes. It asks the view where a place in the world is on the screen, skips what is behind the camera, and writes each label two times: a dark copy first, so that it reads on any background.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LDebugShapesLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LDebugShapesLibrary.cpp)

[`Engine/Docs/Technical/Rendering.md`](../Technical/Rendering.md)

## Where your game draws

<!-- stop {"id": "sprites-hooks", "file": "Engine/Source/Engine/Application/Public/Application/Objects/MApplicationClient.h", "from": "/** Called once per frame before the world is drawn", "to": "virtual void OnDrawUI(", "mark": ["OnRenderBackground(", "OnRender(", "OnDrawUI("], "checked": "83838e402ffd"} -->

Your game class can override any of these three. The first draws behind the sprites and the second over them, both with the renderer. The third gets a canvas for text and screens. In a 3D scene, the first two both draw over the meshes, because the 2D drawing comes after the whole scene.

[`Engine/Source/Engine/Application/Public/Application/Objects/MApplicationClient.h`](../../Source/Engine/Application/Public/Application/Objects/MApplicationClient.h)

[`Engine/Docs/Technical/Rendering.md`](../Technical/Rendering.md)

## Draw your own shapes

<!-- stop {"id": "sprites-own", "file": "Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp", "from": "void MViewportTool::DrawSpriteQuads(", "to": null, "mark": ["Indices[] = {0, 1, 2, 0, 2, 3}", "Renderer.DrawLine(", "FRenderVertex(", "Renderer.DrawTriangles("], "checked": "b3a821ce80ce"} -->

The viewport of the editor draws its sprites with the same functions that your game has. Override `OnRender` in your game class, and you have the renderer. For any shape, fill corners with a place in pixels, a color, and a place in the texture from 0 to 1. Then list the corners of each triangle, and call `DrawTriangles`. Without a texture, pass `nullptr`, and the shape has only its colors.

For simple things there are ready functions. `DrawSprite`, `DrawWorldLine` and `DrawWorldCircle` take places on the 2D plane, and `FillRect`, `DrawTexture` and `DrawLine` take pixels. What you draw later is on top.

[`Engine/Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp`](../../Source/Programs/Editor/Private/Editor/ViewportPanel/Tools/MViewportToolRendering.cpp)

[`Engine/Docs/Technical/Rendering.md`](../Technical/Rendering.md)
