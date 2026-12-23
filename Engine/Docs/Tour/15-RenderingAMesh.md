# Rendering a mesh

<!-- route {"id": "mesh", "family": "picture"} -->

*From an entity to pixels on the screen.*

A mesh goes from the world to a list of instances, and from there to the GPU and its shader.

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

## [FGameDrawing::Draw](09-OneFrame.md#fgamedrawingdraw)

<!-- stop {"id": "game-draw"} -->

## The world as plain data

<!-- stop {"id": "frame-data", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Library/FRenderFrames.cpp", "from": "FRenderFrame FRenderFrames::Build(", "to": null, "mark": ["AddCamera", "AddLights", "AddSprites"], "checked": "37866daa3895"} -->

The engine copies the camera, the lights and the sprites of the world into one structure, with the view mode to draw in. After that, the code that draws them does not need the world.

[`Engine/Source/Engine/Rendering/Private/Rendering/Library/FRenderFrames.cpp`](../../Source/Engine/Rendering/Private/Rendering/Library/FRenderFrames.cpp)

## DrawMeshes

<!-- stop {"id": "draw-meshes", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp", "from": "void MWorldRenderer::DrawMeshes(", "to": null, "mark": ["UpdateInstances", "StartScene"], "checked": "a4e6eeac1615"} -->

The renderer updates its list of meshes, and then adds the scene to the picture.

[`Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp)

## Sending only what changed

<!-- stop {"id": "instances", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp", "from": "void MWorldRenderer::UpdateInstances(", "to": null, "mark": ["Tracker.Gather", "SendMesh(Mesh)", "Pending"], "checked": "043bd0a152da"} -->

The renderer sends only the meshes that changed since the last frame. A mesh that is not loaded waits in a list until it is ready.

[`Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp)

## Sending one mesh

<!-- stop {"id": "send-mesh", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp", "from": "void MWorldRenderer::SendMesh(", "to": null, "mark": ["Assets.FindMesh", "RequestMesh", "Pending.Add", "Renderer.SetInstance"], "checked": "b81ceaeadbe3"} -->

If the mesh is not loaded, the engine asks for it and draws nothing yet. If it is loaded, the renderer gets the mesh and its position.

[`Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp)

## The instance list

<!-- stop {"id": "instance-set", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MInstanceScene.cpp", "from": "void MInstanceScene::Set(", "to": null, "mark": ["Primitives[Slot] = Primitive", "MarkChanged", "MarkCaster"], "checked": "fe1f4f33a0bf"} -->

This list holds each mesh in the scene, in the form that the GPU uses. When one moves, only its data and the shadows near it are made again.

[`Engine/Source/Engine/Rendering/Private/Rendering/MInstanceScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/MInstanceScene.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## The passes of a lit scene

<!-- stop {"id": "record-lit", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp", "from": "void MVulkanScene::RecordLit(", "to": null, "mark": ["FVulkanShadows::Plan", "FVulkanCulling::Record", "FVulkanShadows::Record", "FVulkanMeshPass::Record", "RecordExposure", "RecordBloom"], "checked": "43b2eb48222b"} -->

This is the order of a frame in 3D: the GPU finds what is visible, draws the shadows, and draws the meshes and the sky. Then it adds the water, the clouds, haze and fog, and the glass, smooths the edges, and calculates exposure and bloom. The post processes come last.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp)

## The mesh pass

<!-- stop {"id": "mesh-pass", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp", "from": "void FVulkanMeshPass::RecordPass(", "to": null, "mark": ["BeginRendering", "PushConstants", "DrawBatches", "vkCmdEndRendering"], "checked": "7343be3b8958"} -->

This pass selects the image to draw into, tells the shader where its data is, and draws the meshes in batches. The sky comes last.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp)

## The mesh shader

<!-- stop {"id": "shader", "file": "Engine/Source/Engine/Rendering/Shaders/Mesh.slang", "from": "FVertexOutput VertexMain(", "to": "return Output;", "mark": ["Draw.Primitives[", "PlacePoint", "Transform(Draw.Scene.ViewProjection"], "checked": "f39068b218fd"} -->

This part of the shader runs for each vertex. It finds the position of the mesh, moves the vertex there, and projects it onto the screen.

[`Engine/Source/Engine/Rendering/Shaders/Mesh.slang`](../../Source/Engine/Rendering/Shaders/Mesh.slang)
