# What the camera sees

<!-- route {"id": "sees", "family": "picture"} -->

*From every mesh in the scene to the few triangles that show.*

The CPU gives the GPU a list of all meshes, and the GPU decides what to draw. It first asks about whole meshes, then about small parts of them. So the cost mostly follows what you see, and much less how many triangles the scene has.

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

## [Submitting the frame](09-OneFrame.md#submitting-the-frame)

<!-- stop {"id": "submit"} -->

## [The passes of a lit scene](15-RenderingAMesh.md#the-passes-of-a-lit-scene)

<!-- stop {"id": "record-lit"} -->

## Many versions of small parts

<!-- stop {"id": "sees-levels", "file": "Engine/Source/Engine/Assets/Private/Assets/Meshes/Libraries/LClusterLevelsLibrary.cpp", "from": "void LClusterLevelsLibrary::AddSection(", "to": "Set.Clusters[Index].Parent = Group;", "mark": ["MakeGroups(", "FindBorders(", "Simplify(Works[Index]", ".Parent = Group"], "checked": "a0ae3d7b1d79"} -->

This work is done long before the frame. The engine cuts a mesh into clusters of up to 128 triangles that lie together. Here it takes about 16 clusters at a time and makes the whole group simpler. It does the same with the result, until one cluster is left or nothing gets simpler. The border of a group stays as it is, so a simple group still fits to a detailed one next to it. Loose leaves and blades of grass have no such border: they get fewer and larger, so a far tree stays full. For an imported model, the editor does this work and keeps the result in a file, so a game that you share does not do it again.

[`Engine/Source/Engine/Assets/Private/Assets/Meshes/Libraries/LClusterLevelsLibrary.cpp`](../../Source/Engine/Assets/Private/Assets/Meshes/Libraries/LClusterLevelsLibrary.cpp)

[`Engine/Docs/Technical/Selene.md`](../Technical/Selene.md)

## Whole meshes first

<!-- stop {"id": "sees-mesh", "file": "Engine/Source/Engine/Rendering/Shaders/Cull.slang", "from": "const bool bInView = IsInView(View, Constants.Shadows, Sphere);", "to": 42, "mark": ["IsInView(", "Constants.Pass == 1", "FindSeen(", "AddOnlyCluster(", "AddTasks("], "checked": "9b34501733b0"} -->

Meshes that stand close together are in groups of up to 64, and a shader before this one skips each group that cannot show. This shader then goes through the meshes of the groups that are left, and asks if the sphere around the mesh is in view. With `Constants.Pass`, it also asks what the camera saw last frame. A later stop shows why. A small or far mesh shows just one cluster, and `AddOnlyCluster` draws it at once. `AddTasks` puts the clusters of any other mesh on a list for the next shader. If that list is full, the mesh is drawn whole, so nothing is ever missing from the picture. The same shader also runs for each level of the shadow map, with the sun as the viewer.

[`Engine/Source/Engine/Rendering/Shaders/Cull.slang`](../../Source/Engine/Rendering/Shaders/Cull.slang)

## The right level of detail

<!-- stop {"id": "sees-level", "file": "Engine/Source/Engine/Rendering/Shaders/ClusterCull.slang", "from": "// True when View shows the simpler copy of the group Asked", "to": 15, "mark": ["Group.Error <= GetAllowedError(", "Cluster.Group", "Cluster.Parent"], "checked": "027ded5f2eb6"} -->

Each group knows how far it strays from the full mesh. A cluster shows when its own group is close enough to the full mesh, and the next simpler one is not. No part of the mesh looks at its neighbors to decide. All the clusters of a group, and the simpler ones that replace them, ask the same question and get the same answer, so exactly one version shows and no hole opens. The `r.DetailError` setting is the allowed error in pixels.

[`Engine/Source/Engine/Rendering/Shaders/ClusterCull.slang`](../../Source/Engine/Rendering/Shaders/ClusterCull.slang)

[`Engine/Docs/Technical/Selene.md`](../Technical/Selene.md)

## Three questions for each cluster

<!-- stop {"id": "sees-cluster", "file": "Engine/Source/Engine/Rendering/Shaders/ClusterCull.slang", "from": "// Whether it is in view and faces the viewer is the same in both passes", "to": 33, "mark": ["ClusterOutside", "FacesAway(", "IsOccluded(", "bSeenBefore"], "checked": "f47f98c168bb"} -->

A cluster is skipped when it is outside of the view, when all its triangles show their backs, or when something is in front of it. The first two need only the cluster and the camera. The third needs the depth of what is already drawn, and the next stop shows where that comes from. For a large mesh, a shader before this one asks about blocks of 64 clusters, and can drop a whole block with one question.

[`Engine/Source/Engine/Rendering/Shaders/ClusterCull.slang`](../../Source/Engine/Rendering/Shaders/ClusterCull.slang)

## Drawn in two passes

<!-- stop {"id": "sees-passes", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.cpp", "from": "void LVulkanMeshPassLibrary::Record(", "to": null, "mark": ["RecordPass(Pass, Cull, 0)", "RecordSecondPass(", "RecordPass(Pass, Cull, 1)"], "checked": "3ceb0d7fa8a0"} -->

To know what is hidden, the GPU needs the depth of a picture that is not drawn yet. The trick is that a frame looks much like the one before it. The first pass draws what the camera saw last frame. Its depth then hides most of the rest, and the second pass draws only what is new. A view without perspective has one pass, and does not skip hidden meshes. The `r.OcclusionCulling` setting turns this off for all views.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.cpp)

## Is it behind something?

<!-- stop {"id": "sees-hidden", "file": "Engine/Source/Engine/Rendering/Shaders/Culling.slang", "from": "// The pixels it covers, then the smallest level where they span two texels", "to": "return Nearest < Farthest;", "mark": ["while (Level + 1", "PyramidDepth(", "return Nearest < Farthest;"], "checked": "207d2625a8f1"} -->

The depth of the first pass becomes a pyramid of smaller and smaller images. Each texel keeps the farthest depth of the four below it. The shader picks the level where the sphere covers at most two texels each way, so four reads answer the question for a sphere of any size. The sphere is hidden when its nearest point is farther away than all four. In the depth image, a near point has a larger number than a far one.

[`Engine/Source/Engine/Rendering/Shaders/Culling.slang`](../../Source/Engine/Rendering/Shaders/Culling.slang)

## One call, and the GPU counts

<!-- stop {"id": "sees-draw", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanClustersLibrary.cpp", "from": "void LVulkanClustersLibrary::Draw(", "to": null, "mark": ["vkCmdDrawIndexedIndirectCount(", "Counts,", "Bin.Capacity"], "checked": "cb6d49f70cec"} -->

The CPU does not know how many clusters are left, and does not wait to find out. It records one call for a whole group of draws. The GPU reads the draws and their number from buffers that the culling shader filled a moment before.

[`Engine/Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanClustersLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Vulkan/Libraries/LVulkanClustersLibrary.cpp)

## See what is skipped

<!-- stop {"id": "sees-view", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp", "from": "FRenderViewDesc ClusterCull(\"clustercull\"", "to": "AddMode(Registries, MoveTemp(ClusterCull));", "mark": ["\"clustercull\"", "ESceneViewMode::ClusterCull", "ClusterCullLabels"], "checked": "44c46c1f62ef"} -->

This view mode draws the skipped clusters too. A cluster is green when it is drawn, blue when it is outside of the view, orange when it faces away, and red when something hides it. Type `show clustercull` in the command bar, then `show culling.freeze`, and move the camera. The culling stays where it was, and you see from the side what the camera left out.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp)

[`Engine/Docs/Technical/Views.md`](../Technical/Views.md)

## Add a view mode

<!-- stop {"id": "sees-own", "file": "Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp", "from": "void LRenderViewsLibrary::AddMode(", "to": null, "mark": ["MDebugCategoryRegistry>().Register", "MRenderViewRegistry>().Register", "GetLegend("], "checked": "2ceae813daae"} -->

A view mode is an `FRenderViewDesc`: a name, a label, and one of the outputs that the shaders have. Fill `Ramp` with colors, and `Labels` if the colors need names. Both only point at your arrays, so make those `static`. Then call `LRenderViewsLibrary::AddMode` in the `Register` function of your module. The mode is now in the Show menu and in the `show` command, with a legend made from the colors and labels.

For an output that no shader has yet, add a value to `ESceneViewMode`. In `DebugViews.slang`, add a constant with the same number, and its color to `DebugColor`. Then choose its pipeline in `LVulkanMeshPassLibrary::GetPipeline` and its tonemapping in `LVulkanPostProcessLibrary::GetTonemapMode`. Shipping builds have no view modes.

[`Engine/Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp`](../../Source/Engine/Rendering/Private/Rendering/Libraries/LRenderViewsLibrary.cpp)

[`Engine/Docs/Technical/Renderer.md`](../Technical/Renderer.md)
