# Rendering a mesh

<!-- route {"id": "mesh", "family": "picture"} -->

*From an entity to pixels.*

The path of a mesh: from the world, through the list of instances, to the GPU and its shader.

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

<!-- stop {"id": "frame-data", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Library/FRenderFrames.cpp", "from": "FRenderFrame FRenderFrames::Build(", "to": null, "mark": ["AddCamera", "AddLights", "AddSprites"], "checked": "bbe3da0242e4"} -->

Copies what drawing needs out of the world into one struct: the camera, the lights and the sprites. Drawing reads only the copy, so it can later move to a thread of its own.

[`Engine/Source/Engine/Rendering/Private/Rendering/Library/FRenderFrames.cpp`](../../Source/Engine/Rendering/Private/Rendering/Library/FRenderFrames.cpp)

## DrawMeshes

<!-- stop {"id": "draw-meshes", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp", "from": "void MWorldRenderer::DrawMeshes(", "to": null, "mark": ["UpdateInstances", "StartScene"], "checked": "33631cc4b4fd"} -->

Brings the renderer's list of meshes up to date, then adds the scene to the next picture.

[`Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp)

## Sending only what changed

<!-- stop {"id": "instances", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp", "from": "void MWorldRenderer::UpdateInstances(", "to": null, "mark": ["Tracker.Gather", "SendMesh(Mesh)", "Pending"], "checked": "72e90954614f"} -->

Only entities that changed since the last frame are sent, so a still scene costs nothing here. Meshes that are still loading wait until they are ready.

[`Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp)

## Sending one mesh

<!-- stop {"id": "send-mesh", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp", "from": "void MWorldRenderer::SendMesh(", "to": null, "mark": ["Assets.FindMesh", "RequestMesh", "Pending.Add", "Renderer.SetInstance"], "checked": "49041d496acb"} -->

If the mesh is not loaded, it is requested and nothing shows yet. Otherwise it goes to the renderer, with its place in the world.

[`Engine/Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp`](../../Source/Engine/Rendering/Private/Rendering/MWorldRenderer.cpp)

## The instance list

<!-- stop {"id": "instance-set", "file": "Engine/Source/Engine/Rendering/Private/Rendering/MInstanceScene.cpp", "from": "void MInstanceScene::Set(", "to": null, "mark": ["Primitives[Slot] = Primitive", "MarkChanged", "MarkCaster"], "checked": "fbaaa6edebe6"} -->

The list of placed meshes, as the GPU sees it. Only changed slots are uploaded, and only the shadows around a moved object are redrawn.

[`Engine/Source/Engine/Rendering/Private/Rendering/MInstanceScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/MInstanceScene.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## The passes of a lit scene

<!-- stop {"id": "record-lit", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp", "from": "void MVulkanScene::RecordLit(", "to": null, "mark": ["FVulkanShadows::Plan", "FVulkanCulling::Record", "FVulkanShadows::Record", "FVulkanMeshPass::Record", "RecordExposure", "RecordBloom"], "checked": "e35a4d22457e"} -->

The order of a lit frame: plan the shadows, cull on the GPU, draw shadows, draw meshes, then exposure and bloom.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/MVulkanScene.cpp)

## The mesh pass

<!-- stop {"id": "mesh-pass", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp", "from": "// The second pass draws over the first", "to": null, "mark": ["BeginRendering", "PushConstants", "DrawBatches", "vkCmdEndRendering"], "checked": "9ec3b50963f9"} -->

Selects the image to draw into, gives the shader the addresses of its data, and draws everything in a few batches. The GPU's culling has already chosen what is in them.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Library/FVulkanMeshPass.cpp)

## The mesh shader

<!-- stop {"id": "shader", "file": "Engine/Source/Engine/Rendering/Shaders/Mesh.slang", "from": "FVertexOutput VertexMain(", "to": "return Output;", "mark": ["Draw.Primitives[", "PlacePoint", "Transform(Draw.Scene.ViewProjection"], "checked": "1dc5f8b7aeff"} -->

For each vertex: look up its mesh, move it to its place in the world, and project it to the screen. Shaders reload when their file changes.

[`Engine/Source/Engine/Rendering/Shaders/Mesh.slang`](../../Source/Engine/Rendering/Shaders/Mesh.slang)
