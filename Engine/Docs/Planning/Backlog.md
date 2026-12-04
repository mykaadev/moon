# Backlog

## Waiting work

| Item | Why it waits | Needs |
| --- | --- | --- |
| Test runner panel: suites, smoke runs, screenshot compare | `Build.sh --test` covers it for now | a result format, the panel, screenshot compare |
| Splash screen while a project loads (approved board) | the Launcher works without it | a borderless window before the main one; loading steps reported as they run |
| Project screenshots as Launcher thumbnails | no project saves one yet | a game saves a screenshot on quit |
| More templates: 2D side view, 3D third person | their features come first | side view (done), 3D |
| Project-less editor, for engine content | each project has its own editor | a decision on where engine content lives |
| Players rebinding controls | no menu for it yet | a user layer for `.input` files, and a menu |
| More than one gamepad | no local multiplayer game | players, one gamepad each |
| Mouse movement and wheel as action axes | no game needs them | — |
| Textures load twice at start | small cost | the asset manager keeps the checked textures |
| Play in a new window | the application draws one window | several windows |
| Source control status in the editor | the branch shows in the status bar | a git status reader |
| Keyboard focus order per panel | scale and contrast are done | a focus order in the UI layer |
| Node graph widget | no material or behavior graph yet | 3D materials |
| Agent activity in the viewport | no MCP adapter yet | the MCP adapter |
| Ray and shape queries and joints in 2D; collision layers in 2D and 3D | Moon Miner needs none; 3D has queries and wheel joints | — |
| 3D joints other than wheels: hinges, sliders, ropes, welds | the rover needs only wheels | — |
| A 3D sample that drives a rover over the Outpost terrain | 5.7 has no sample | a rover behavior, the Outpost height field |
| A limit on playing sounds, the quietest dropped, and a benchmark with thousands of sounds | Moon Miner plays a few sounds at once | a game with many sound sources |
| The GPU's name and driver in benchmark reports | the renderer cannot read them yet | the Vulkan renderer |
| Particles, 2D lights, tilemaps, skeletal animation, navigation, localization, plugins, networking | no game needs them yet | a game that does |

## Shortcuts to evaluate

| Shortcut | Where | What doing it right takes |
| --- | --- | --- |
| A reference inside an instance always reads as an override | `FScene` instance writing, `prefab.apply`, `prefab.revert` | compare and copy references through the map from prefab ids to instance ids |
| An instance whose prefab cannot load loses its overrides when saved | `FScene::ReadObjects`, `WriteObject` | keep unread overrides and write them back, or refuse to save that object |
| Lookups by name scan the whole world | `MWorld::Find` | a name index the world keeps |
| Component lists come from compiler type names, filtered by substrings | `MWorld::GetComponentNames` | mark internal components in the registry |
| EnTT is in a public header | `World/MWorld.h` | keep the storage behind a private implementation |
| Entity numbers ride in the physics' user-data pointers | `FBox2D::ToUserData`, `FBox3D::ToUserData` | a map from body to entity |
| Meshes and height maps of 3D colliders load on the game thread, in the step that first needs them | `MPhysics3D::FindHull`, `FindHeightMap`, `MPhysics3DAssets` | load them with the scene, on a loading worker |
| Hull and height-field data is kept per physics world, by asset, and never freed while the world lives | `MPhysics3D::Hulls`, `HeightMaps` | shared, reference-counted collision assets |
| The editor's view draws convex hulls and height fields only where the physics runs; in the edit world a height field is a box and a hull draws nothing | `FPhysics3DDebug::AddColliderShapes` | outlines made from the assets, outside the physics |
| Scale changes only convex hulls; spheres, boxes, capsules and height fields ignore it | `MPhysics3D::MakeShape` | scaled shapes, or a warning in Details |
| Details shows every Collider 3D field for every shape | `FCollider3DComponent` | edit conditions in reflection |
| A height field on a moving body stays static, with a warning | `FBox3D::GetType` | none planned: terrain is static |
| A body is made again when any of its settings change, losing its sleep state | `MPhysics3D::TakeEntity` | change damping, gravity scale and shape materials in place |
| 3D debug lines need a 3D scene; a frame without meshes starts one for them | `MWorldRenderer::DrawMeshes` | debug lines as a pass of their own |
| The editor's overlay draws 3D debug lines with its 2D lines, without depth | `FViewportSteps::AddShape` | the editor's view drawn by the 3D renderer |
| Contact points are the first point of the first manifold | `MPhysics3D::ReadEvents` | all points, or their average |
| Box3D is fetched as a whole release, not as the files the engine uses | `ThirdParty.cmake` | none planned: it is built from many files |
| A second behavior of one type is known by its place (`Spinner-2`) | `MComponentRegistry::GetParts`, scene files | a lasting id per behavior, saved with it |
| Screenshot and scripted-click options are in Shipping builds | `MApplication::ApplyCommandLine`, `ApplyScriptedClicks` | compile them out of Shipping |
| Assets drop only on the view and asset fields, not the Outliner | `SContentBrowserPanel::DrawTile`, `SViewportPanel::DrawPane` | the Outliner as a drop target |
| Asset pickers have no search | `SPropertyGrid::DrawAssetMenu` | a search field in the menu |
| Only the engine's asset fields name their kind | `FAssetId` properties without `AssetType` | name the kind on every reflected asset id |
| Details resets several entities to type defaults, not prefab values | `SDetailsPanel::DrawMany` | a base per entity |
| Prefab apply copies components through text | `CopyComponents` in the prefab commands | copy through reflection, as paste does |
| Apply changes other instances outside undo | `prefab.apply` | record its changes in the transaction |
| References between assets are found by searching text | `FAssetCommands::FindInText`, `entity.references` | an index of references built from reflection |
| A name is cleared so the uniqueness check skips the entity | `MakeUniqueName`, `edit.paste`, `prefab.place` | pass the entity to leave out; a name index |
| `property.set` writes first and rolls back from text; limits read vectors as float arrays | `SetOrReset`, `IsWithinLimits` | read into a temporary, check, then assign |
| The unsaved count writes the whole scene as text after each change | `MSceneDocument::GetUnsavedCount` | dirty marks from transactions |
| Play in the editor repeats the game's draw sequence; no scene background | `SViewportPanel` Play, `MEditor::Play` | one shared world-frame draw |
| A prefab tab with unsaved changes keeps old values when its files change | `MEditor::FollowContentChanges` | merge the outside change, or offer to reopen |
| Outside Linux, the file watcher lists every content file each second | `MFileWatcher::CompareStamps` | `ReadDirectoryChangesW`, or the scan on a worker |
| Rebuild and Restart links over the running editor | `MEditor::Restart` | on Windows, rename the running program before linking |
| Piloting writes two commands per move | `FViewport::UpdatePilot` | one transaction per pilot move |
| Insights' live link goes through files | `FInsightsLink` | a socket stream of new frames |
| Insights has no Assets or Memory channels | `FInsights::GetChannels` | asset-load zones, a memory tracker |
| GPU times are whole-frame phases, not each pass | `MVulkanFrames::TraceTimes` | a timestamp pair per pass and per render target |
| Each texture upload waits for the GPU | `MVulkanDevice::UploadPixels` | gather uploads and send them with the frame |
| Every pass waits for everything before it | `MVulkanDevice::TransitionImage` | barriers with the exact stages and accesses |
| The Vulkan renderer was never run under the validation layer | this machine has no layer installed | install `vulkan-validation-layers`, run Moon Miner and the editor with `-Validation` |
| The Vulkan renderer is not built or run on Windows yet | `MVulkanDevice::GetTraceOffset`, the Slang download | build and run it with MinGW on Windows |
| Without Vulkan 1.3 the programs do not start | `MRenderer::Create` | none planned: Vulkan 1.3 is required |
| A reloaded shader is matched to its pipeline by name in code | `MRenderer::BeginFrame` | pipelines that know their shader, in one list |
| The compiler's options are written twice | `engine_shaders`, `MShaderReloader::StartCompile` | one list the build passes to the program |
| Mesh images have no mipmaps, so far textures shimmer; sRGB is decoded after filtering | `MRenderer::CreateMesh`, `Mesh.slang` | mipmaps made on upload, sRGB image formats |
| Meshes read no normal maps, occlusion or other image slots | `FGltfFile` | the full glTF material |
| glTF images must be PNG | `FGltfFile::AddMaterials` | JPEG and KTX2 |
| Normals turn with the node's matrix, not its inverse transpose, so uneven scale bends them | `FGltfFile::AddPrimitive`, `Mesh.slang` | the inverse transpose |
| Both sides of every triangle are drawn | `MVulkanScene::CreateMeshPipeline` | back faces culled, double-sided as a material flag |
| A mesh's GPU upload waits for the GPU on the main thread | `MRenderer::CreateMesh` | uploads on a transfer queue |
| Only the brightest sun lights the scene; the sky light is the same from every direction | `FRenderFrames::Build`, `Mesh.slang` | several lights; image-based sky light (Atmosphere) |
| Exposure is measured from 1024 points of the image | `Exposure.slang` | a histogram of the whole image |
| AgX is built from its description with our own constants, not matched to other tools | `Tonemap.slang` | a check against reference images |
| Placed meshes are sorted and written to the GPU again every frame | `MVulkanScene::WriteInstances` | instances that stay on the GPU, updated when they move |
| Culling drops what is outside the view only, not what is hidden behind other meshes | `Cull.slang` | occlusion culling from the last frame's depth |
| Each kind of mesh is its own indirect draw, binding its own buffers | `MVulkanScene::Record` | meshes in shared buffers, one draw call for all |
| Timed debug shapes stay where they were drawn when the origin moves | `MDebugDraw` | shapes that move with the origin |
| A scene file does not keep the world's origin; a game that saves far away saves its own | `FScene` | an origin in the scene settings |
| Worker threads show as "Thread N" | `FInsights::GetThreadName` | name threads when they start |
| The same parsing and text in several places | `--location`, the clipboard header, build progress | one parser and one constant each |
| Moon Miner's look is constants: stars, arrow | `MMoonMinerGame.h` | reflected fields on the View component |
| Outpost's rock scatter lists its meshes in six fixed slots, because a property cannot be a list | `FRockScatterComponent` | `TArray` properties of structs, in the Details panel and in scene files |
| Outpost's scattered rocks exist only while the game runs: the editor shows none, and moving a slider means a restart | `MRockScatter` | a scatter that runs in the edit world and again when a setting changes |
| Outpost's scatter has no tests: a project's tests see only its `Public` headers | `MRockScatter`, `Source/Outpost/Tests` | project tests that can include `Private` headers, or the scatter's math in a library of its own |
| Outpost's scattered rocks are one entity each, so 21,000 rocks cost 21,000 entities, and their transforms are gathered and written to the GPU every frame: 100,000 rocks run at about 20 frames a second | `MRockScatter` | a static instance list: one entity, many transforms, written to the GPU once |
| The sky light lights the night side of the Earth as much as the regolith's bounce lights the base | `Mesh.slang` | a sky light that is limited to a region, or a per-mesh "no sky light" flag |
| Outpost's scene was written by a script outside the repository, which turns a layout in meters into one object file each, because the editor has no 3D view to place things in | `Content/Scenes/Outpost` | the 3D editor view (5.8): placing, snapping to the ground, and saving from there |
| Moon Miner's HUD messages are worded in code | `MMoonMinerGame.cpp` | message nodes in `Hud.widget`, shown by flags |
