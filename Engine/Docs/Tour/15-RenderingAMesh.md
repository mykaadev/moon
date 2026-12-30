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

## [LGameDrawingLibrary::Draw](09-OneFrame.md#lgamedrawinglibrarydraw)

<!-- stop {"id": "game-draw"} -->

## The world as plain data

<!-- stop {"id": "frame-data", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp", "from": "FRenderFrame LRenderFramesLibrary::Build(", "to": null, "mark": ["AddCamera", "AddLights", "AddSprites"], "checked": "6bf1250ab63f"} -->

The engine copies the camera, the lights, the sprites and the particles of the world into one structure, with the view mode to draw in and the post processes of the camera. After that, the code that draws them does not need the world.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LRenderFramesLibrary.cpp)

## DrawMeshes

<!-- stop {"id": "draw-meshes", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp", "from": "void MWorldRenderer::DrawMeshes(", "to": null, "mark": ["UpdateInstances", "StartScene"], "checked": "593298489eab"} -->

The renderer updates its list of meshes, finds the textures of the particles, and then adds the scene to the picture.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp)

## Sending only what changed

<!-- stop {"id": "instances", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp", "from": "void MWorldRenderer::UpdateInstances(", "to": null, "mark": ["Tracker.Gather", "SendMesh(Mesh)", "Pending"], "checked": "226b6f68db23"} -->

The renderer sends only the meshes that changed since the last frame. A mesh that is not loaded waits in a list until it is ready.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp)

## Sending one mesh

<!-- stop {"id": "send-mesh", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp", "from": "void MWorldRenderer::SendMesh(", "to": null, "mark": ["Assets.FindMesh", "RequestMesh", "Pending.Add", "Renderer.SetInstance"], "checked": "4fee17c06aab"} -->

If the mesh is not loaded, the engine asks for it and draws nothing yet. If it is loaded, the renderer gets the mesh and its position. A mesh that code made is there at once.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MWorldRenderer.cpp)

## The instance list

<!-- stop {"id": "instance-set", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MInstanceScene.cpp", "from": "void MInstanceScene::Set(", "to": null, "mark": ["Primitives[Slot] = Primitive", "MarkChanged", "MarkCaster"], "checked": "6d6509a93e13"} -->

This list holds each mesh in the scene, in the form that the GPU uses. When one moves, only its data, its [group](23-WhatTheCameraSees.md) and the shadows at its old and its new place are made again.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MInstanceScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MInstanceScene.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## The passes of a lit scene

<!-- stop {"id": "record-lit", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScene.cpp", "from": "LVulkanSkyLibrary::RecordTables(Pass);", "to": "LVulkanPostProcessLibrary::RecordPostProcesses(Pass);", "mark": ["LVulkanCullingLibrary::Record(", "LVulkanShadowsLibrary::Record(", "LVulkanMeshPassLibrary::Record(", "RecordExposure", "RecordBloom", "RecordPostProcesses"], "checked": "d3b2c4485bae"} -->

This is the order of a frame in 3D: the GPU finds what is visible, draws the shadows, and draws the meshes and the sky. Then it adds the water, the clouds, haze and fog, and the glass, smooths the edges, draws the particles of effects over them, and calculates exposure and bloom. The post processes come last.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Objects/MVulkanScene.cpp)

## The mesh pass

<!-- stop {"id": "mesh-pass", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.cpp", "from": "void LVulkanMeshPassLibrary::RecordPass(", "to": null, "mark": ["BeginRendering", "PushConstants", "DrawBatches", "vkCmdEndRendering"], "checked": "3c6367d6b986"} -->

This pass selects the image to draw into, tells the shader where its data is, and draws the meshes in batches. When the GPU skips hidden meshes, the pass runs two times: first for the meshes that the last frame showed, then for those that came into view. The sky comes after it, so the GPU works out the sky only where there is no mesh.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.cpp)

## The mesh shader

<!-- stop {"id": "shader", "file": "Engine/Source/Engine/Rendering/Shaders/Mesh.slang", "from": "FVertexOutput VertexMain(", "to": "return Output;", "mark": ["Draw.Primitives[", "PlacePoint", "Transform(Draw.Scene.ViewProjection"], "checked": "48ab7e3bba3d"} -->

This part of the shader runs for each vertex. It finds the position of the mesh, moves the vertex there, bends it in the wind when the mesh is soft, and projects it onto the screen.

[`Engine/Source/Engine/Rendering/Shaders/Mesh.slang`](../../Source/Engine/Rendering/Shaders/Mesh.slang)
