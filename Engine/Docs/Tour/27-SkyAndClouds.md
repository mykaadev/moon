# Sky and clouds

<!-- route {"id": "sky", "family": "picture"} -->

*From the angle of the sun to a sunset with clouds.*

There is no picture of a sky in the engine. The color comes from how air scatters light, so one rotation of the sun changes the sky, the light and the clouds together. The expensive parts are kept in small images, and made again only when they must be.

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

## [LGameDrawingLibrary::Draw](09-OneFrame.md#fgamedrawingdraw)

<!-- stop {"id": "game-draw"} -->

## [The world as plain data](15-RenderingAMesh.md#the-world-as-plain-data)

<!-- stop {"id": "frame-data"} -->

## A module adds the sky

<!-- stop {"id": "sky-view", "file": "Engine/Source/Features/Atmosphere/Private/Atmosphere/Subsystems/SAtmosphereSubsystem.cpp", "from": "void SAtmosphereSubsystem::AddSky(", "to": null, "mark": ["FindSky(World)", "View.SunDirection", "View.Sky = Seen;", "View.SkyLight"], "checked": "c5961233044b"} -->

The renderer knows nothing about a Sky component. When it collects the lights, it calls `AddToView` on each subsystem of the world, and the Atmosphere module writes the sky into the view as plain values. The sun is the Directional Light on the same entity. There is no property for the time of day: the rotation of that entity is the time of day.

[`Engine/Source/Features/Atmosphere/Private/Atmosphere/Subsystems/SAtmosphereSubsystem.cpp`](../../Source/Features/Atmosphere/Private/Atmosphere/Subsystems/SAtmosphereSubsystem.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## [The passes of a lit scene](15-RenderingAMesh.md#the-passes-of-a-lit-scene)

<!-- stop {"id": "record-lit"} -->

## Three images for the air

<!-- stop {"id": "sky-tables", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanSkyLibrary.cpp", "from": "// Each table reads the ones before it", "to": "EScenePipeline::SkyView, Constants);", "mark": ["HasSameAir(", "SkyTransmittance", "SkyScattering", "SkyGroundLight", "EScenePipeline::SkyView"], "checked": "fc23ba6cda08"} -->

Three small images keep how the air changes light: how much gets through, how much is scattered more than one time, and how much of it the sky sends to the ground. Each has the answers for every height of the sun. So a sun that moves does not change them, and they are made again only when the properties of the Sky change. The last image, the sky around the camera, is made each frame.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanSkyLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanSkyLibrary.cpp)

[`Engine/Docs/Technical/Sky.md`](../Technical/Sky.md)

## The whole sky in a small image

<!-- stop {"id": "sky-around", "file": "Engine/Source/Engine/Rendering/Shaders/SkyTables.slang", "from": "float4 SkyViewMain(", "to": null, "mark": ["FromSkyView(", "Collect(", "SunAt("], "checked": "83b8e32ecfa6"} -->

Each texel is one direction. `Collect` goes along it in 40 steps, and adds the light that the air sends to the eye. The image is only 192 by 108 texels, and yet the horizon is sharp, because the texels lie closer together near the horizon, where the colors change quickly. The pixels of the picture then only read it. The sun itself is not in the image. The sky shader draws its disk at full size.

[`Engine/Source/Engine/Rendering/Shaders/SkyTables.slang`](../../Source/Engine/Rendering/Shaders/SkyTables.slang)

## The light comes from the same image

<!-- stop {"id": "sky-light", "file": "Engine/Source/Engine/Rendering/Shaders/SkyLight.slang", "from": "const float3 Scale = AboveAir(", "to": "Constants.Scene.AmbientGround =", "mark": ["SunFromSpace(", "Constants.Scene.SunLight = Light;", "AmbientSky", "AmbientGround"], "checked": "56894a15552d"} -->

A sunset must also be red on the ground. Before these lines, the shader reads the small image in 1024 directions up and as many down, and adds them. Here it writes the results straight into the data that all mesh shaders read: the sun behind the air, one color from above, and one from below. The CPU never sees these values, so nothing waits for them.

[`Engine/Source/Engine/Rendering/Shaders/SkyLight.slang`](../../Source/Engine/Rendering/Shaders/SkyLight.slang)

## What the clouds keep

<!-- stop {"id": "sky-kept", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.cpp", "from": "void LVulkanCloudsLibrary::RecordShadow(", "to": null, "mark": ["Noise.bDrawn", "RecordNoise(", "bCloudShadowChanged", "EScenePipeline::CloudShadow"], "checked": "6ce92ac6abcd"} -->

The shapes of the clouds come from three images of noise. The GPU makes them one time, so there are no cloud images on the disk. The shadow of the clouds is one image, 20 km wide. It is drawn in the space of the clouds and moves in steps of one kilometer. So the wind does not make a new one each frame, but a sun that turns does.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.cpp)

## Through a cloud, step by step

<!-- stop {"id": "sky-march", "file": "Engine/Source/Engine/Rendering/Shaders/CloudMarch.slang", "from": "for (int Index = 0; Index < MostSteps", "to": "Distance += Step;", "mark": ["GetShareUp(", "Step * ClearStep", "FindEdge(", "GetCloudToSun(", "Through *= Kept;"], "checked": "04a3ccaa4f1f"} -->

For each pixel of an image of half the size, the shader goes along the line of sight and asks how much cloud there is. In clear air it takes long steps. When it hits a cloud, it goes back to find the edge, so neighbor pixels agree and the edge has no dots. Inside, it looks toward the sun at each step. It keeps shares of light and no colors, so the fog shader can add the color of the light later, together with the haze. No step uses an older frame, so a fast camera leaves no trails.

[`Engine/Source/Engine/Rendering/Shaders/CloudMarch.slang`](../../Source/Engine/Rendering/Shaders/CloudMarch.slang)

[`Engine/Docs/Technical/Clouds.md`](../Technical/Clouds.md)

## Set the time of day

<!-- stop {"id": "sky-own", "file": "Engine/Source/Features/Atmosphere/Tests/AtmosphereTests.cpp", "from": "FEntity MakeSun(", "to": 11, "mark": ["FRotator(-Elevation", "Illuminance = Lux", "AddComponent<CSkyComponent>()"], "checked": "c04ada784bae"} -->

This helper of a test makes a whole sky from code: a transform, a Directional Light and a Sky on one entity. The light points down by the height of the sun in degrees. 45 is a bright day, 2 is a sunset, and a few degrees below 0 is dusk. To let the time go on, turn the entity a little each frame in a behavior of your own. The weather is a component too: change `Coverage`, `Density` or `Wind` of the Clouds with `EditComponent`, and the next frame shows it. Add `Atmosphere` to the dependencies of your module to use the components.

[`Engine/Source/Features/Atmosphere/Tests/AtmosphereTests.cpp`](../../Source/Features/Atmosphere/Tests/AtmosphereTests.cpp)

[`Engine/Docs/Technical/Sky.md`](../Technical/Sky.md)

## Change the view from your own module

<!-- stop {"id": "sky-add", "file": "Engine/Source/Features/Atmosphere/Private/Atmosphere/Subsystems/SAtmosphereSubsystem.cpp", "from": "void SAtmosphereSubsystem::RegisterSubsystem(", "to": "AddFog(World, View);", "mark": ["Type.UsedWith", "Type.bInEditor = true;", "RegisterSubsystem<SAtmosphereSubsystem>", "SAtmosphereSubsystem::AddToView("], "checked": "7f9fed933f6e"} -->

The sky uses nothing that your module cannot use. Derive a class from `SSubsystem` and override `AddToView`. It gets the world and the `FSceneView` of the frame, after the engine put the camera and the sun into it. So you can change the exposure or the sun, or add fog of your own. Then register the class as here, and call that from the `Register` function of your module.

`UsedWith` names the components that need the subsystem, and a world without any of them never makes it. `bInEditor` makes it in the worlds of the editor too, so the viewport shows the same as the game.

[`Engine/Source/Features/Atmosphere/Private/Atmosphere/Subsystems/SAtmosphereSubsystem.cpp`](../../Source/Features/Atmosphere/Private/Atmosphere/Subsystems/SAtmosphereSubsystem.cpp)

[`Engine/Docs/Technical/World.md`](../Technical/World.md)
