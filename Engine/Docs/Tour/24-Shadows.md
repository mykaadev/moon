# Shadows

<!-- route {"id": "shadows", "family": "picture"} -->

*From a mesh that moves to the shadow under it.*

The shadow map is a very large image of the scene as the sun sees it, and only the parts that the camera looks at exist. The engine keeps those parts from frame to frame, and draws one again only when something in it changes or the sun turns.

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

## [Sending only what changed](15-RenderingAMesh.md#sending-only-what-changed)

<!-- stop {"id": "instances"} -->

## [The instance list](15-RenderingAMesh.md#the-instance-list)

<!-- stop {"id": "instance-set"} -->

## Remember what changed

<!-- stop {"id": "shadows-caster", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Objects/MInstanceScene.cpp", "from": "void MInstanceScene::MarkCaster(", "to": null, "mark": ["FlagCastsShadows", "Caster.Radius", "Caster.Moved", "ChangedCasters.Add("], "checked": "0b3d551556cd"} -->

When a mesh moves, the old shadow must go and a new one must appear. So the instance list calls this function two times: before the change with the old place of the mesh, and after it with the new one. Only the sphere around the mesh is kept, a larger one when the wind bends the mesh, and how far the mesh moved. Far away, where one texel of the shadow map is wide, a tiny step does not show, so the shadow waits until the steps add up. A mesh that casts no shadow leaves no mark.

[`Engine/Source/Engine/Rendering/Private/Rendering/Objects/MInstanceScene.cpp`](../../Source/Engine/Rendering/Private/Rendering/Objects/MInstanceScene.cpp)

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## [The passes of a lit scene](15-RenderingAMesh.md#the-passes-of-a-lit-scene)

<!-- stop {"id": "record-lit"} -->

## The GPU plans its own work

<!-- stop {"id": "shadows-steps", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.cpp", "from": "if (Shadows.ChangedCount > 0)", "to": "ShadowSettle, Update, VkExtent2D(PageGroups, 1));", "mark": ["ShadowChange", "ShadowSway", "ShadowKeep", "ShadowAsk", "ShadowPlan", "ShadowOffer", "ShadowGive", "ShadowTile", "ShadowSettle"], "checked": "0e8740ad98b6"} -->

The map is divided into pages of 128 by 128 texels, and the pages live in one image with a fixed number of places. These small shaders manage the places like memory. They mark the pages that a change touched, keep the ones that are still right, collect the missing ones, and give them a free place, or the place of a page that nobody looked at for the longest time. `ShadowTile` gives the pages a place to be drawn: first where something moved, then where a page already waited, and last where the GPU only moves something a little, such as plants in the wind. A page that gets no such place keeps its old content, and `ShadowSettle` makes it wait for the next frame. The CPU only starts the steps. `ShadowGive` even gets its number of threads from a buffer that the steps before it wrote.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.cpp)

[`Engine/Docs/Technical/Shadows.md`](../Technical/Shadows.md)

## Keep, draw again, or let go

<!-- stop {"id": "shadows-keep", "file": "Engine/Source/Engine/Rendering/Shaders/ShadowUpdate.slang", "from": "const bool bSeen = Pages.Marks[Place] != 0", "to": "Pages.Table[Place] = Entry;", "mark": ["bSeen", "IsMarked(", "Page.Owner = 0;", "GetBudget()", "ShadowEntryStale;"], "checked": "707a4eadc72b"} -->

This is where a scene that stands still becomes cheap: a page without a change is kept as it is, and so is one where a mesh moved too little to show. A changed page is drawn again, even if that is every page of the frame. Where nothing changed but plants that sway in the wind, a page waits for its turn, which comes every fourth frame. Only after a frame with more meshes or tiles than there was room for, a limit applies: half of the pages that the last frame drew, and then two times as many with each frame. The pages past the limit keep their old content and wait. A changed page that no pixel needed for four frames is not worth a new drawing, so it gives its place back.

[`Engine/Source/Engine/Rendering/Shaders/ShadowUpdate.slang`](../../Source/Engine/Rendering/Shaders/ShadowUpdate.slang)

## Large tiles, small pages

<!-- stop {"id": "shadows-draw", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.cpp", "from": "// The casters' draws follow the camera's", "to": "sizeof(FShadowArgs));", "mark": ["DrawBatches(", "VK_ATTACHMENT_LOAD_OP_LOAD", "vkCmdDrawIndirect("], "checked": "8cf2e6d6bff6"} -->

A mesh is not drawn into each page alone, because a large one would be drawn many times. It goes into tiles of 4 by 4 pages. Then the pages of this frame are copied to their places in the map, and all other pages stay untouched. The culling shaders fill the draws, and they leave out each mesh that touches no page of this frame.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.cpp)

## Is this point in the sun?

<!-- stop {"id": "shadows-read", "file": "Engine/Source/Engine/Rendering/Shaders/Lighting.slang", "from": "float SunShadow(", "to": null, "mark": ["GetShadowLevel(", "SampleShadow(Scene, Sharp,", "lerp(Lit, SampleShadow("], "checked": "a4617ae8717e"} -->

The light code asks this for each point that faces the sun. There are up to 16 levels, and the texels of each are twice as wide as those of the one before. A point uses the level whose texels are about as wide as its pixel, so a shadow is about as sharp far away as near the camera. Between two levels the result blends, so you see no line. The shadows also fade out before the `Distance` of the light ends.

[`Engine/Source/Engine/Rendering/Shaders/Lighting.slang`](../../Source/Engine/Rendering/Shaders/Lighting.slang)

## When a page is missing

<!-- stop {"id": "shadows-find", "file": "Engine/Source/Engine/Rendering/Shaders/ShadowPages.slang", "from": "public FShadowPlace FindShadowPage(", "to": null, "mark": ["Found.Level < Pages.LevelCount", "Pages.Table[", "ShadowEntryValid"], "checked": "5cadf4fd9d36"} -->

A page that the camera needs for the first time is not there yet. The search then goes on to the next level, where a page covers twice the width. The last level always keeps its pages around the camera, so the search ends with an answer. For a moment you see a softer shadow, and not a hole in it.

[`Engine/Source/Engine/Rendering/Shaders/ShadowPages.slang`](../../Source/Engine/Rendering/Shaders/ShadowPages.slang)

## Ask for the next frame

<!-- stop {"id": "shadows-mark", "file": "Engine/Source/Engine/Rendering/Shaders/ShadowMark.slang", "from": "void MarkMain(", "to": null, "mark": [".Load(int3(Inside, 0))", "GetShadowLevel(", "Mark(Sharp, Position)"], "checked": "3fdd5eb4c342"} -->

After the meshes are drawn, their depth tells where each pixel is in the world. This shader marks the pages that those places need, and the next frame makes them. It reads one pixel of each square of four by four, a different one each frame. It also looks a little past the edges of the picture, so the pages are often there before the camera turns to them.

[`Engine/Source/Engine/Rendering/Shaders/ShadowMark.slang`](../../Source/Engine/Rendering/Shaders/ShadowMark.slang)

## Look at the pages

<!-- stop {"id": "shadows-view", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp", "from": "FRenderViewDesc ShadowLevels(\"shadow.levels\"", "to": "AddMode(Registries, MoveTemp(ShadowUpdates));", "mark": ["\"shadow.levels\"", "\"shadow.pages\"", "\"shadow.updates\""], "checked": "29dbabc0d9bb"} -->

Type `show shadow.updates` in the command bar. Red is a page that is drawn in this frame, and green is a page that was kept. Yellow is a place whose own page is missing, so it shows a coarser one. While nothing moves, not even the camera, nothing is red. If much stays red, look for a mesh that moves without need, or a sun that turns quickly. The Directional Light has the settings: `Distance`, `Sharpness`, and two biases against dark stripes.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp)

[`Engine/Docs/Technical/Shadows.md`](../Technical/Shadows.md)

## A shadow for a mesh from code

<!-- stop {"id": "shadows-own", "file": "Engine/Source/Features/MeshPartition/Private/MeshPartition/Partition/Objects/MPieceChildren.cpp", "from": "void MPieceChildren::ShowPiece(", "to": null, "mark": ["FindOrMake(", "LGeneratedChildrenLibrary::SetMesh(", "&CStaticMeshComponent::Material"], "checked": "6b261b7a3538"} -->

Blockout shapes and terrain are meshes that the engine makes in code, and this is all they do to get a shadow. To do the same, fill an `FMeshData`. For a large mesh, call `LMeshClustersLibrary::Cut` on it, in a job. Give it to the asset loader with `MAssetLoader::AddMeshData` under an id of your own, and put that id in a Static Mesh component, as `SetMesh` does here. `bCastShadows` is on unless you turn it off. The instance list then marks each change, and the shadow follows. Only the sun and the moon cast shadows, not lamps.

[`Engine/Source/Features/MeshPartition/Private/MeshPartition/Partition/Objects/MPieceChildren.cpp`](../../Source/Features/MeshPartition/Private/MeshPartition/Partition/Objects/MPieceChildren.cpp)

[`Engine/Docs/Technical/Shadows.md`](../Technical/Shadows.md)
