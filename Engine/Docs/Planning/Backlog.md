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
| Mouse movement and wheel as action axes | Outpost's photo mode looks with the arrows and the right stick instead | — |
| Textures load twice at start | small cost | the asset manager keeps the checked textures |
| Play in a new window | the application draws one window | several windows |
| Source control status in the editor | the branch shows in the status bar | a git status reader |
| Keyboard focus order per panel | scale and contrast are done | a focus order in the UI layer |
| Node graph widget | no material or behavior graph yet | 3D materials |
| Agent activity in the viewport | no MCP adapter yet | the MCP adapter |
| Ray and shape queries and joints in 2D; collision layers in 2D and 3D | Moon Miner needs none; 3D has queries and wheel joints | — |
| 3D joints other than wheels: hinges, sliders, ropes, welds | the rover needs only wheels | — |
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
| The editor's overlay draws 3D debug lines with its 2D lines, without depth | `FViewport::AddShape` | the editor's view drawn by the 3D renderer |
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
| Insights' live link goes through files | `FInsightsLink` | a socket stream of new frames |
| Insights has no Assets or Memory channels | `FInsights::GetChannels` | asset-load zones, a memory tracker |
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
| Both sides of every triangle are drawn | `MVulkanScene::CreateGraphicsPipeline` | back faces culled, double-sided as a material flag |
| Auto exposure puts the scene's average at 0.18, so an auto-exposed EV reads 0.79 stops below a light meter's; manual EV values follow the meter | `Exposure.slang` | a choice between the two calibrations, or a compensation default |
| Front faces are taken as counterclockwise, which holds for imported glTF because its axis change mirrors and the view mirrors back; a mesh made another way with the other winding is lit from behind | `MVulkanScene::CreateGraphicsPipeline` | the winding stored with each mesh at import |
| A mesh's GPU upload waits for the GPU on the main thread | `MRenderer::CreateMesh` | uploads on a transfer queue |
| Only the brightest sun lights the scene; the sky light is the same from every direction | `FRenderFrames::Build`, `Mesh.slang` | several lights; image-based sky light (Atmosphere) |
| Exposure is measured from 1024 points of the image | `Exposure.slang` | a histogram of the whole image |
| AgX is built from its description with our own constants, not matched to other tools | `Tonemap.slang` | a check against reference images |
| Placed meshes are sorted and written to the GPU again every frame | `MVulkanScene::WriteInstances` | instances that stay on the GPU, updated when they move |
| Culling drops what is outside the view only, not what is hidden behind other meshes | `Cull.slang` | occlusion culling from the last frame's depth |
| Shadow casters are culled per cascade on the GPU by the cascade's box, with the side toward the sun left open; a caster far toward the sun is drawn into every cascade it crosses | `MVulkanScene::Record`, `Cull.slang` | caster culling against the box swept toward the sun, and per-cascade draw lists that skip empty cascades |
| Every cascade is drawn again every frame, even when nothing in it moved | `MVulkanScene::RecordShadows` | cache far cascades and redraw them every few frames or when the sun or a caster moves |
| The shadow map is one 2x2 atlas of 32-bit depth, made per view | `MVulkanScene::ReserveShadowMap` | a layered image or 16-bit depth, shared by views of the same scene |
| Casters in front of a cascade's near plane are flattened onto it in the vertex shader, which can stretch a large triangle that crosses it | `Shadow.slang` | depth clamp (a device feature), or a near plane fitted to the casters |
| Shadow filtering is a fixed 3x3 of hardware comparisons; soft shadows do not widen with distance from the caster | `Mesh.slang` | a Poisson or PCSS filter, with a blue-noise rotation |
| Cascade blending samples two cascades in the blend band, with no dithering | `Mesh.slang` | a dithered pick of one cascade |
| The view-space fade uses the distance along the view, so turning the camera moves where shadows end | `Mesh.slang` | fade by the cascade's sphere |
| The orthographic camera's cascades are cut by twice the distance along the view, a guess at what a top-down view needs | `FShadowCascades::Build`, `Mesh.slang` | cascades fitted to the visible box of an orthographic view |
| The false-color ramp is written twice: in C++ for the legend and in the tonemapper | `FLightDebug`, `Tonemap.slang` | one table the shader reads from a buffer |
| The brightness probe reads one pixel, a frame or two late, and only the last scene drawn into each target | `MVulkanScene::ReadFinished` | an averaged area, and a probe per request |
| Bloom has fixed weights: no threshold, no lens dirt, the same spread at every resolution | `Bloom.slang`, `MVulkanScene::RecordBloom` | a per-level radius, set from the camera |
| The first bloom step damps bright pixels by their brightness (a "Karis average"), which also darkens a small bright lamp's glow a little | `Bloom.slang` | measure against a reference and keep it only on the first level |
| Bloom images are separate images per level, made per view | `MVulkanScene::ReserveBloom` | one image with mips, shared memory between views |
| Golden images are compared on the GPU and driver of the machine that stored them; another GPU may differ by more than the tolerance | `Tests/Golden`, `FGoldenImages::Compare` | references per GPU vendor, or a perceptual comparison |
| A captured frame waits only for meshes and textures, up to 600 frames, not for anything else that loads | `MApplication::Run` | a "ready" state each system reports |
| The light probe, legend and golden capture are drawn into the window's frame, so a capture includes the UI over the game | `MApplication::CaptureLastFrame` | capture the game's picture before the UI |
| Each kind of mesh is its own indirect draw, binding its own buffers | `MVulkanScene::Record` | meshes in shared buffers, one draw call for all |
| Timed debug shapes stay where they were drawn when the origin moves | `MDebugDraw` | shapes that move with the origin |
| The entity handle's templates are defined in the world's header: a file that uses them without it links in Debug and fails only in Shipping | `MEntity.h`, `MWorld.h` | the definitions reachable from the handle's own header |
| A scene file does not keep the world's origin; a game that saves far away saves its own | `FScene` | an origin in the scene settings |
| Worker threads show as "Thread N" | `FInsights::GetThreadName` | name threads when they start |
| Mesh picking and the wireframe read the glTF file again, images too, on the main thread, once per mesh | `FViewportScene::FindPickMesh` | the asset manager keeps the positions and indices it loaded |
| Picking tests every mesh's box, one by one | `FViewportScene::TraceMeshes` | a bounding volume tree, shared with the GPU culling of 5.5 |
| The Lighting and Complexity view modes of the board are not built | `SViewportPanel::DrawToolBar` | debug outputs in the mesh shader |
| Unlit is an even 1.2-nit sky shown at a fixed exposure, not a shader of its own | `FViewportScene::MakeSceneView` | an unlit debug output in the mesh shader |
| Sprites always draw over meshes in the editor's view | `SViewportPanel::RenderPane` | sprites drawn in the 3D scene with depth |
| Wireframe lines are 2D lines drawn without depth | `FViewportScene::GetWireframe` | a line pipeline in the 3D scene |
| The viewport's world writers (Snap to Floor, the piloted camera, Camera from View, the shortcut hold lapsing) have no tests: the editor's tests are pure math and cannot make an editor or step its frames | `FViewportEdits`, `MEditor::HoldShortcuts` | an editor test harness that opens a world and steps frames headless |
| A selected camera's frustum assumes a 16:9 picture | `FViewportScene::AddSelectionLines` | the game's aspect ratio in the project settings |
| The badges are drawn with circles and lines; the icon font has no sun, cloud or camera | `SViewportPanel::DrawBadge` | the glyphs added to the icon font |
| Snap to Floor sends five lines straight down from the top of the selection's box, rather than sweeping its shape | `FViewportEdits::FindFloor` | a sweep of the selection's shape against the meshes under it |
| Snap to Floor starts its lines a centimeter above the selection's box, so a surface beside the box that reaches above its bottom (a table it sits half inside) wins over the floor below; a box more than a centimeter under the ground finds no ground | `FViewportEdits::FindFloor` | a sweep of the selection's shape, starting from where it stands |
| The editor's mesh traces are timed in Insights but have no count and no view of their own | `FViewportScene::TraceMeshes` | a "mesh traces per frame" counter and view in the engine-wide view registry |
| F and Snap to Floor wait while the selection has a mesh not loaded and any asset is still loading, since the asset manager cannot say whether one mesh is on its way or failed | `FViewportScene::GetEntityBounds` | a per-mesh loading state from the asset manager |
| Tracing in the editor's view sees only static meshes with a glTF file: procedural, terrain and scattered surfaces are missed, and the first trace of a mesh reads its file on the main thread | `FViewportScene::TraceMeshes` | the mesh data kept once on the CPU with its tree, for clicks and snapping; the depth under the mouse read back for the orbit's point and the place point |
| Piloting matches the camera's vertical field of view only, not its near clip or the game's frame and aspect | `FViewportEdits::Pilot` | the near clip in the editor's scene view, and the game's aspect from its settings for a letterbox |
| A piloted camera loses its roll | `FViewportEdits::WriteCamera` | a view camera that can roll |
| The cursor is not hidden or held in place while flying or orbiting, and the mouse's motion stops at the window's edge | `FViewportNavigation::Navigate` | relative mouse motion and a cursor lock in the engine's input, shared with the game's free camera |
| A double-click in the Content Browser places the asset at the view's target on the ground plane, not on the surface there | `FContentBrowser`, `MEditor::GetViewCenter` | the place point under the middle of the view |
| The viewport panel swaps the current pane's camera in and out of its data | `FViewport::SelectPane` | viewport functions that take the pane they work on |
| The gizmo's drag writes transforms directly each frame, and brings every transform of the world up to date | `FViewportEdits::UpdateDrag` | change tracking in the world |
| The viewport's overlay (badges, frames, the gizmo) is drawn as 2D lines by the UI | `FViewport::GetOverlay` | depth-tested lines and shapes in the renderer |
| The same parsing and text in several places | `--location`, the clipboard header, build progress | one parser and one constant each |
| Moon Miner's look is constants: stars, arrow | `MMoonMinerGame.h` | reflected fields on the View component |
| Outpost's rock scatter lists its meshes in six fixed slots, because a property cannot be a list | `FRockScatterComponent` | `TArray` properties of structs, in the Details panel and in scene files |
| Outpost's scattered rocks exist only while the game runs: the editor shows none, and moving a slider means a restart | `MRockScatter` | a scatter that runs in the edit world and again when a setting changes |
| Outpost's scatter has no tests: a project's tests see only its `Public` headers | `MRockScatter`, `Source/Outpost/Tests` | project tests that can include `Private` headers, or the scatter's math in a library of its own |
| Outpost's scattered rocks are one entity each, so 21,000 rocks cost 21,000 entities, and their transforms are gathered and written to the GPU every frame: 100,000 rocks run at about 20 frames a second | `MRockScatter` | a static instance list: one entity, many transforms, written to the GPU once |
| The sky light lights the night side of the Earth as much as the regolith's bounce lights the base | `Mesh.slang` | a sky light that is limited to a region, or a per-mesh "no sky light" flag |
| Outpost's scene was written by a script outside the repository, which turns a layout in meters into one object file each, because the editor has no 3D view to place things in | `Content/Scenes/Outpost` | the 3D editor view (5.8): placing, snapping to the ground, and saving from there |
| Outpost finds its setup prefab by looking through every prefab for the Outpost Game component | `FOutpostSetup::FindSettings` | the project's `StartupData` naming it, once the game may edit `Outpost.project` |
| A structure that needs several shapes gets one child entity for each: the hangar's two walls and back wall in the scene, its floor, apron and ramp in the Hangar Bay prefab | `Content/Scenes/Outpost`, `Prefabs/Hangar` | several shapes on one collider, or a mesh collider for static props |
| Outpost's small rocks have no collision | `MRockScatter` | hulls for them, once many static hulls are measured |
| Cargo that a bay holds at the start is told apart as stock by the bay's touches in the first physics step, so the hangar's own crate stack does not count | `MCargoDelivery::Deliver` | a per-instance override that takes Cargo off a placed prefab, or a sensor query of what overlaps it now |
| Outpost's tests read collider shapes with a copy of the engine's asset reader, which is private to the Engine module | `Source/Outpost/Tests/OutpostTests.cpp` | a public `IPhysics3DAssets` that reads from an `MAssetRegistry` |
| The HUD makes the 3D view again from the view camera, as the renderer keeps only its 2D view | `MOutpostGame::MakeView` | the renderer keeps the last frame's 3D `FCameraView` |
| The compass strip and the bay marker are drawn in code | `SOutpostHud` | widget nodes placed at a world point, and lines in `SUIPainter` |
| Outpost's HUD messages are worded in code | `SOutpostHud::Draw` | message nodes in `Hud.widget`, shown by flags |
| The chase camera's cast leaves out only the rover's body, not its wheels | `MChaseCamera` | casts that leave out an entity and everything under it, or collision layers |
| Sensors do not notice height fields: Box3D asserts when it tests a sensor against one | `MPhysics3D::MakeShape` | a Box3D release that tests sensors against height fields and meshes |
| A hull with too many edges for Box3D (255 half edges) is made again with half the corners, down to 8 | `MPhysics3D::FindHull` | hulls simplified to the limit, so detail goes where the shape needs it |
| Moon Miner's HUD messages are worded in code | `MMoonMinerGame.cpp` | message nodes in `Hud.widget`, shown by flags |
