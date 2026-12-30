# Light on a pixel

<!-- route {"id": "light", "family": "picture"} -->

*From a lamp in the scene to a color on the screen.*

The picture is made with real units: lamps have candela, and the sun has lux. A pixel adds only the lamps that are near it. The exposure then brings the result into the range of a screen, as the eye does.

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

## Collecting the lamps

<!-- stop {"id": "light-gather", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp", "from": "void LRenderFramesLibrary::AddLocalLights(", "to": null, "mark": ["Each<CPointLightComponent", "FTransform::Blend(", "Each<CSpotLightComponent", "MakeLight("], "checked": "e8b660eb1728"} -->

Point lights and spot lights both become the same plain struct. A point light is a spot light whose cone is open all around, so the shader needs one formula and no branch. The place is a blend of the last two fixed steps, as for a mesh, so a lamp on a moving car does not shake.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp)

## Lamps in cells

<!-- stop {"id": "light-grid", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LLightGridsLibrary.cpp", "from": "FLightGrid LLightGridsLibrary::Build(", "to": null, "mark": ["FitSlices(", "AddLight(", "Cell.First = First;", "Grid.Lights["], "checked": "37817fa93c1c"} -->

A scene can have thousands of lamps, but each one reaches only a small place. So the view is cut into 16 by 9 by 24 cells, and each cell lists the lamps that reach into it. With perspective, each slice of cells is deeper than the one before, so cells are about as deep as they are wide. All lists lie in one array. The first loop finds which lamps each cell needs, the second gives each cell its range, and the third fills the ranges. A view takes the nearest 4096 lamps, and a cell holds at most 256.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LLightGridsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LLightGridsLibrary.cpp)

[`Engine/Docs/Technical/Renderer.md`](../Technical/Renderer.md)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## [The passes of a lit scene](15-RenderingAMesh.md#the-passes-of-a-lit-scene)

<!-- stop {"id": "record-lit"} -->

## Light each pixel one time

<!-- stop {"id": "light-pixel", "file": "Engine/Source/Engine/Rendering/Shaders/Visibility.slang", "from": "float4 ResolveMain(", "to": null, "mark": ["GetPacked(", "FindSurface(", "EvaluateSurface("], "checked": "d8e691f699e1"} -->

Where meshes overlap, a pixel is drawn more than one time, and light is expensive. So the meshes first write only which triangle a pixel shows. This shader runs after all of them. It finds the triangle again, works out the point on it, reads the images of its material, and calculates the light one time. A pixel of a material made of nodes has its light already, so the shader only copies it. When edges are smoothed over frames, a twin of it runs, which also writes how far each pixel moved. The `r.VisibilityBuffer` setting turns this off, to compare the two ways.

[`Engine/Source/Engine/Rendering/Shaders/Visibility.slang`](../../Source/Engine/Rendering/Shaders/Visibility.slang)

## Adding the lamps

<!-- stop {"id": "light-loop", "file": "Engine/Source/Engine/Rendering/Shaders/Lighting.slang", "from": "const FLightGrid LightGrid = Scene.LightGrid;", "to": "LightIlluminance(Light, Offset) * LightNdotL;", "mark": ["FindLights(", "GetLight(", "Light.Range * Light.Range", "Response("], "checked": "5d74f138e15d"} -->

The sun is already added when this loop starts, with its shadow. The loop then goes only through the lamps of the cell of this pixel. The tests are ordered by cost: first the distance, then if the surface faces the lamp, and at the end the full formula of the material. Lamps cast no shadows, so their light also goes through walls. Set a range that ends at the wall.

[`Engine/Source/Engine/Rendering/Shaders/Lighting.slang`](../../Source/Engine/Rendering/Shaders/Lighting.slang)

## How strong a lamp is here

<!-- stop {"id": "light-lamp", "file": "Engine/Source/Engine/Rendering/Shaders/Lighting.slang", "from": "float3 LightIlluminance(", "to": null, "mark": ["10000.0 / Distance2", "Window", "Cone"], "checked": "1d382ccffa04"} -->

Real light gets four times weaker when the distance doubles, but it never becomes zero. A lamp that never ends could not be sorted into cells. So `Window` follows the real law near the lamp, and brings the light smoothly to zero at its range. The factor 10000 is there because candela count in meters, and the engine counts in centimeters.

[`Engine/Source/Engine/Rendering/Shaders/Lighting.slang`](../../Source/Engine/Rendering/Shaders/Lighting.slang)

## How bright is the picture?

<!-- stop {"id": "light-exposure", "file": "Engine/Source/Engine/Rendering/Shaders/Exposure.slang", "from": "const bool bMeasured = Constants.Exposure.Measured > 0.5;", "to": "Constants.Exposure.Measured = 1.0;", "mark": ["Target = log2(", "clamp(Target", "Follow", "Constants.Exposure.Scale"], "checked": "9f32d83deb1e"} -->

Before these lines, the shader reads 32 by 32 points of the picture and takes the mean of their logarithms, so one bright lamp does not make all the rest dark. The exposure then moves toward that value over some time, as eyes get used to the dark. The picture was drawn with the exposure of the last frame. `Scale` is the new exposure divided by that one, and the tonemapper corrects the picture with it. All this stays on the GPU, so the CPU waits for nothing.

[`Engine/Source/Engine/Rendering/Shaders/Exposure.slang`](../../Source/Engine/Rendering/Shaders/Exposure.slang)

[`Engine/Docs/Technical/Light.md`](../Technical/Light.md)

## Bloom and screen colors

<!-- stop {"id": "light-bloom", "file": "Engine/Source/Engine/Rendering/Shaders/Tonemap.slang", "from": "const float Cover = saturate(Scene.a);", "to": "const float3 Display = ToPicture", "mark": ["lerp(Light, Glow", "Constants.Exposure.Scale", "ToPicture("], "checked": "b3b923045cee"} -->

Bloom is a chain of smaller images. Each one is the mean of the one before, and then they are added up again from the smallest. That gives a wide and soft glow with a few cheap reads. `lerp` mixes the glow in and does not add it, so bloom spreads the light and does not make the whole picture brighter. At the end, `ToPicture` runs the tonemapper, which fits light of any strength into the colors of a screen.

[`Engine/Source/Engine/Rendering/Shaders/Tonemap.slang`](../../Source/Engine/Rendering/Shaders/Tonemap.slang)

## A new property for a light

<!-- stop {"id": "light-own", "file": "Engine/Source/Engine/World/Public/World/Components/CPointLightComponent.h", "from": "struct CPointLightComponent final", "to": null, "mark": ["float Intensity", "float Range", "MPROPERTY("], "checked": "cd7316f8641c"} -->

A value that a lamp has starts here. Add a member with `MPROPERTY`, and the editor shows it and the scene file saves it, with nothing else to write. A spot light is a component of its own, `CSpotLightComponent`, so add it there too if you want both. Then add the value to `FRenderLight`, the struct that the renderer gets, and to `MakeLight`, which fills it. `AddLocalLights` reads your member and passes it on. `AddMeshLights` calls `MakeLight` for the lamps inside a mesh file, so it needs a value as well.

[`Engine/Source/Engine/World/Public/World/Components/CPointLightComponent.h`](../../Source/Engine/World/Public/World/Components/CPointLightComponent.h)

[`Engine/Docs/Technical/Light.md`](../Technical/Light.md)

## And on to the shader

<!-- stop {"id": "light-send", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MRendererScenes.cpp", "from": "void MRenderer::DrawLight(", "to": null, "mark": ["Light.Position - Scene->View.Eye", "Drawn.Range", "Scene->Lights.Add("], "checked": "71aad7f43070"} -->

This function copies a lamp into the struct that the GPU reads. Copy your value here too. Add it to `FDrawLight` in C++ and at the same place to `FLight` in `LightGrid.slang`, then use it in `LightIlluminance`. The size of `FDrawLight` is written in a check below the struct, so change the number there. If the two structs do not match, the build stops at the line that compares them. Positions are relative to the camera, because small numbers stay exact far from the origin of the world.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MRendererScenes.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MRendererScenes.cpp)

[`Engine/Docs/Technical/Renderer.md`](../Technical/Renderer.md)
