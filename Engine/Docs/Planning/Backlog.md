# Backlog

## Waiting work

| Item | Why it waits | Needs |
| --- | --- | --- |
| Compile-cache sharing between worktrees lives in the machine's ccache settings (base folder above the repo, no folder in the hash, 30 GB), not in the repo | set by hand on 2026-12-05 when fresh worktrees were rebuilding everything (13% cache hits) | the same settings passed from EngineSettings.cmake to the cache through its launcher, so every machine and CI gets them |
| Test runner panel: suites, smoke runs, screenshot compare | `Build.sh --test` covers it for now | a result format, the panel, screenshot compare |
| Splash screen while a project loads (approved board) | the Launcher works without it | a borderless window before the main one; loading steps reported as they run |
| Project screenshots as Launcher thumbnails | no project saves one yet | a game saves a screenshot on quit |
| More templates: 2D side view, 3D third person | their features come first | side view (done), 3D |
| Project-less editor, for engine content | each project has its own editor | a decision on where engine content lives |
| Players rebinding controls | no menu for it yet | a user layer for `.input` files, and a menu |
| More than one gamepad | no local multiplayer game | players, one gamepad each |
| Mouse movement and wheel as action axes | the free camera looks with the arrows and the right stick instead | — |
| Textures load twice at start | small cost | the asset manager keeps the checked textures |
| Play in a new window | the application draws one window | several windows |
| Source control status in the editor | the branch shows in the status bar | a git status reader |
| Keyboard focus order per panel | scale and contrast are done | a focus order in the UI layer |
| A test that opens a panel's tab menu on a dock node with several tabs and checks Close Other Tabs | the UI has no way to drive clicks in a test, and a headless run cannot open the menu | a UI test driver that sends mouse input to ImGui |
| Node graph widget | no material or behavior graph yet | 3D materials |
| Agent activity in the viewport | no MCP adapter yet | the MCP adapter |
| Ray and shape queries and joints in 2D; collision layers in 2D | Moon Miner needs none; 3D has queries, layers, wheels, fixed joints and hinges | R.40 |
| 3D joints beyond fixed joints and hinges: sliders, ball joints, ropes, springs, a readout of a joint's angle, Wheel 3D as a joint type | Outpost needs only wheels, and hinges cover doors and lids | R.43 |
| A limit on playing sounds, the quietest dropped, and a benchmark with thousands of sounds | Moon Miner plays a few sounds at once | a game with many sound sources |
| The GPU's name and driver in benchmark reports | the renderer cannot read them yet | the Vulkan renderer |
| Particles, 2D lights, tilemaps, skeletal animation, navigation, localization, plugins, networking | no game needs them yet | a game that does |
| Counts are grouped ("12,480") and given singular or plural words by hand, in about 35 places | one helper for all of them is an engine-wide pass | a Core helper that formats a count with its noun |
| `FLT_MAX` stays in four files outside Assets (SUICanvas, SUIPainter, MInstanceScene, MPhysics3D) | `FMath::MaxFloat` came with the Assets cleanup | each module's cleanup uses `FMath::MaxFloat` |
| Three test folders keep their own copy of the temporary folder and the string printer for failed checks | test targets have no shared include folder | one test-support header that every test target can include |
| Three files outside Core read TOML through toml++ directly instead of `FTomlNode` (FAssetMetaFile, FInputActionFile, FGoldenImages) | the Core cleanup made `FTomlNode`; moving each reader belongs to its module's cleanup | each file read through `FTomlNode`, then toml++ leaves every module's dependencies but Core's |
| Modules outside Core still call the standard library where `FSystem`, `FMemory` and `FMath` now exist: clocks, sleeps and environment values in FCookedFile, FImageFile, FGltfFile, MAudio, MSound, FCook and MVulkanDevice; `std::memcpy` in FCookedFile and FImageFile; a few math calls (SInsights' `std::ceil`, MVulkanScene, FScatterRules' `frexp`/`ldexp`) | the Core cleanup moved only Core and the files it touched | each module's cleanup moves its calls onto the Core libraries |
| The packed-bytes reader and writer of `.mtrace` files (`Put`, `Take`, `PutText`, `TakeText`, with bounds checks) is private to the trace recording, while FCookedFile and FImageFile copy values in and out by hand | one user so far | a shared Core library of packed values that all three use, made when the cooked and image files move over |
| Seven files outside Core still end a lambda with `} });` from an older formatter setting (MScatter, MTerrain, FAreas, MFlipbooks, FProjectSettings, FViewportScene, OutpostTests) | the formatter no longer makes it, but formatting again does not undo it | each module's cleanup puts the closing braces on their own lines by hand |

## Shortcuts to evaluate

| Shortcut | Where | What doing it right takes |
| --- | --- | --- |
| Hiding or showing an entity in the editor, switching the viewport between the playing game and the editor's view of it, or a mesh read again from its changed file, sends every mesh of the world again | `MWorldRenderer::SetEditRules`, `SViewportPanel::UseMeshRules` | sending only the entities under the hidden one, and those showing the reloaded mesh |
| Waiting for a mesh to load is not covered by a test, as it needs an asset manager and a GPU | `MWorldRenderer::SendMesh` | a test renderer without a GPU |
| Levels of detail switch at once, at one rule's sizes for every mesh | `Cull.slang` (ChooseLod) | sizes per mesh in its import settings, and a blend (dithered fade) between two levels |
| The Cascade Volumes view draws the slices of the live view, which from the camera lie along the picture's edges; it does not follow frozen culling | `FVulkanShadows::AddCascadeVolumes` | cascade culling that follows a frozen view, so one can fly out and look at the volumes |
| Empty draws between busy ones in a run of draws are still issued; only the run's tail is cut | `Cull.slang`, `FVulkanSceneDraws::DrawBatches` | busy draws packed to the front of each run by the culling pass |
| Freed primitive and section records are reused but never closed up, so a scene that once held many meshes keeps its GPU memory and culls its free sections | `MInstanceScene` | compaction once more than half the records are free |
| The editor's drop preview is a second world gathered into the edit scene, so it shows in every pane, and a drag that starts or ends sends the preview's slots again | `MMeshTracker::Gather`, `SViewportPanel::RenderMeshes` | none needed while previews are a few meshes |
| Moving the world's origin sends every mesh again | `MWorldRenderer::DrawMeshes` | a shift in place on the GPU, if the hitch shows up |
| The draw records are written whole each frame, one per batch and view, though they change only when batches come or go | `FVulkanSceneDraws::WriteDraws` | keeping them per view when scenes have thousands of batches |
| Every level of detail of a mesh is a section of its own, so culling tests a three-level mesh three times, once per level | `MInstanceScene`, `Cull.slang` | one cull per primitive that picks its level's sections, if culling shows up in the GPU time |
| The Sandbox's mixed-scene level-of-detail timing (11.9 to 6.9 ms) was measured with the screen-size rule that the error rule replaced when the two were merged | Performance page, levels of detail row | the Sandbox's `-Spheres` run measured again with `r.LodError` 1 and 0 |
| A reference inside an instance always reads as an override | `FScene` instance writing, `prefab.apply`, `prefab.revert` | compare and copy references through the map from prefab ids to instance ids |
| An instance whose prefab cannot load loses its overrides when saved | `FScene::ReadObjects`, `WriteObject` | keep unread overrides and write them back, or refuse to save that object |
| Lookups by name scan the whole world | `MWorld::Find` | a name index the world keeps |
| Component lists come from compiler type names, filtered by substrings | `MWorld::GetComponentNames` | mark internal components in the registry |
| EnTT is in a public header | `World/MWorld.h` | keep the storage behind a private implementation |
| Entity numbers ride in the physics' user-data pointers | `FBox2D::ToUserData`, `FBox3D::ToUserData` | a map from body to entity |
| A 2D body is destroyed and made again on any change to its Body 2D settings or its Collider 2D, and when its entity is switched off, so it wakes and loses its touches | `MPhysics2D::TakeEntity` | changes in place, as in 3D (R.40) |
| Height maps are read, and height fields built, on the game thread in the step whose collider first needs them: 19 ms of Outpost's 22–26 ms first step | `MPhysics3D::FindHeightMap`, `MakeShape` | height fields built on the workers beside the meshes, or saved built (R.31) |
| A collider spawned after the scene loads makes its step wait while its mesh is read and its collision made | `MPhysics3D::PrepareCollisions` | the wait per scene instance, once scenes stream in |
| The physics holds the CPU copy of each mesh a collider uses, so it notices a new copy after a reload | `MPhysics3D::FAssetCollision::Mesh` | a reload signal from the loader |
| Mesh collision and height fields made from assets are kept per physics world, by asset, and freed only with the world; the asset data under them is shared | `MPhysics3D::Collisions`, `HeightMaps` | collision shared between worlds, freed with the scene |
| A body keeps its height field when the image under it changes; only height fields made after get the new heights | `MPhysics3D::FindHeightMap` | the field made again when the loader's copy of the image is a new one, as mesh collision is |
| A ball or capsule collision piece that is not round becomes its hull with a log line, not an entry in the import report | `MPhysics3D::MakePieces` | a physics check of the pieces at import, written to the report |
| Balls and capsules stay round under uneven scale, at the smallest axis, with one warning per body; a height field takes the size of its scale, not its sign, so it is never mirrored | `MPhysics3D::MakePieceShapes`, `FBox3D::GetScaledCollider` | such pieces made as hulls when the scale is uneven |
| A Mesh collider is a sensor or not as a whole, never piece by piece; triangle shapes raise no sensor events | `MPhysics3D::MakeMeshShapes` | a sensor flag per piece from the node's name |
| A static body of several pieces puts each piece in the broad phase on its own | `MPhysics3D::MakeMeshShapes` | Box3D's compound shapes for static bodies, once a scene has many of them |
| A height field on a moving body stays static, with a warning | `FBox3D::GetType` | none planned: terrain is static |
| Writing back after a step, each moved body works out its parent chain's new place on its own, so a vehicle's chassis is worked out once per wheel | `MPhysics3D::ComputeNewWorld` | the new places kept for the step, once bodies nest deeper than a parent and its children |
| A kinematic body under a moving parent sweeps to where its parent was as the step began, so it trails it by one step | `MPhysics3D::TakeEntity` | colliders joining their parent's body (R.41) |
| 3D debug shapes need a 3D scene; a frame without meshes starts one for them | `FRenderFrames::Build`, `MWorldRenderer::DrawMeshes` | debug shapes as a pass of their own |
| 3D collider layers are free names: a typo makes a new layer, the 65th name shares Default with an error in the log, and Details has no list to pick from | `FCollider3DComponent::Layer`, `MPhysics3D::AddLayer` | layers named in the project settings and picked from a list (R.42) |
| Every 3D layer collides with every other; layers only filter casts and overlaps | `MPhysics3D::MakeShape` | layers that ignore each other (R.42) |
| A 3D joint is made again on any change but its motor's speed and torque, has no break force and no mass override | `MPhysics3D::TakeJoint` | settings changed in place, joint events and breaking (R.43) |
| A Joint 3D to the world holds on to a static body of its own, made with the joint | `MPhysics3D::TakeJoint` | none planned: Box3D joins two bodies, and an anchor where the joint is keeps the frame exact far from the origin |
| A body that gains or loses `FBody3DEvents` has its shapes made again, so contacts restart and it hears what it already rests on; one that starts listening while it touches another listener does not hear that touch begin, since the pair goes on | `MPhysics3D::TakeEntity`, `ForgetTouches` | none planned: Box3D sets the contact-event flag when a contact begins |
| Each touch event finds its pair by a walk over the touching pairs, so a step costs events × pairs; pairs are kept only for listeners and sensors | `MPhysics3D::SetTouching` | a map by the pair, kept in the order the pairs began, once a scene has many triggers |
| A dynamic body whose rotational inertia would overflow single precision (about 100 m across at water's density) is made lighter by one factor on all its shapes, with a warning | `MPhysics3D::LimitInertia`, `FBox3D::GetInertiaDensityScale` | none planned: Box3D keeps inertia in floats; such bodies belong static or kinematic |
| A shape that overlaps more than 256 triangles of a static mesh at once meets only the first 256, and Box3D logs "complex mesh detected"; the content check's large dynamic copies dropped on their own triangles meet it | Box3D's mesh contact buffer | static compound shapes or smaller triangle meshes per chunk, if real content meets it |
| The physics content check checks meshes as whole assets with default density, not as the scenes place them (scale, density, Body 3D type) | `FPhysics3DContentCheck::CheckMeshes` | a pass over the colliders that scenes and prefabs place, beside the height fields |
| Box3D is fetched as a whole release, not as the files the engine uses | `ThirdParty.cmake` | none planned: it is built from many files |
| A second behavior of one type is known by its place (`Spinner-2`) | `MComponentRegistry::GetParts`, scene files | a lasting id per behavior, saved with it |
| Screenshot and scripted-click options are in Shipping builds | `FApplicationCommandLine::Apply`, `FScriptedClicks` | compile them out of Shipping |
| Assets drop only on the view and asset fields, not the Outliner | `SContentBrowserPanel::DrawTile`, `SViewportPanel::DrawPane` | the Outliner as a drop target |
| Asset pickers have no search | `SPropertyGrid::DrawAssetMenu` | a search field in the menu |
| Only the engine's asset fields name their kind | `FAssetId` properties without `AssetType` | name the kind on every reflected asset id |
| Details resets several entities to type defaults, not prefab values | `SDetailsPanel::DrawMany` | a base per entity |
| Prefab apply copies components through text | `CopyComponents` in the prefab commands | copy through reflection, as paste does |
| Apply changes other instances outside undo | `prefab.apply` | record its changes in the transaction |
| References between assets are found by reading every text that may name them | `FAssetFiles::FindInText` (walks the TOML tree), `entity.references` | an index of references built from reflection |
| A material's `"Cells"` is read by a small JSON key scanner in the mesh reader | `FGltfReader::ReadCells`, `FindTopKey` | a Core JSON reader, once a second reader needs one |
| A name is cleared so the uniqueness check skips the entity | `MakeUniqueName`, `edit.paste`, `prefab.place` | pass the entity to leave out; a name index |
| `property.set` writes first and rolls back from text; limits read vectors as float arrays | `MWorldCommandRunner::SetProperty`, `FWorldCommands::CheckLimits` | read into a temporary, check, then assign |
| The unsaved count writes the whole scene as text after each change | `MSceneDocument::GetUnsavedCount` | dirty marks from transactions |
| Play in the editor repeats the game's draw sequence; no scene background | `SViewportPanel` Play, `MEditor::Play` | one shared world-frame draw |
| A prefab tab with unsaved changes keeps old values when its files change | `MEditor::FollowContentChanges` | merge the outside change, or offer to reopen |
| Outside Linux, the file watcher lists every content file each second | `MFileWatcher::CompareStamps` | `ReadDirectoryChangesW`, or the scan on a worker |
| Rebuild and Restart links over the running editor | `MEditor::Restart` | on Windows, rename the running program before linking |
| Insights' live link goes through files | `FInsightsLink` | a socket stream of new frames |
| Insights has no Assets or Memory channels | `FInsights::GetChannels` | asset-load zones, a memory tracker |
| Each texture upload waits for the GPU | `MVulkanDevice::UploadImage` | gather uploads and send them with the frame |
| The window's image waits for all earlier work before the frame is copied into it, as the wait for the acquired image covers every stage | `FVulkanBarriers::UseUntracked` | the acquire wait at the transfer stage only |
| Work sent at once (uploads, mipmaps) ends with a barrier that makes every write visible to every later use | `MVulkanDevice::SubmitNow` | each caller names what it wrote, through `FVulkanBarriers` |
| An image's first use in a frame waits for all of its last use in an earlier frame, as the last use is kept per image, not per frame slot | `FVulkanBarriers::Use` | none planned: the cost is one barrier per kept image per frame |
| The Vulkan renderer was never run under the validation layer | this machine has no layer installed | install `vulkan-validation-layers`, run Moon Miner and the editor with `-Validation` |
| The Vulkan renderer is not built or run on Windows yet | `MVulkanDevice::GetTraceOffset`, the Slang download | build and run it with MinGW on Windows |
| Without Vulkan 1.3 the programs do not start | `MRenderer::Create` | none planned: Vulkan 1.3 is required |
| The compiler's options are written twice | `engine_shaders`, `MShaderReloader::StartCompile` | one list the build passes to the program |
| Model images in KTX2 files are not read | `FGltfFile::ReadImage` | a KTX2 reader |
| Standalone textures (sprites, UI, height maps) are neither cooked nor compressed, and no texture picks its own compression | `MRenderAssets::LoadTexture` | per-file cooking with packaging (R.67), if measured to be worth it |
| A normal image read from its source would upload as four 8-bit channels, not two | `FGltfFile::LoadImages` | BC5 and two-channel images (R.69) |
| Occlusion images would be cooked as BC7, though one channel fits BC4 in half the space | `FCook::CookModel` | BC4, once occlusion images are read and it is measured |
| A `.gltf` model, with its files beside it, always loads from its source | `FCookedFile::CanCook` | a key over every file the model reads |
| Every load of a `.glb` reads and hashes it, and reads it again when it has no cooked files | `MAssetLoader::ReadCooked` | a key kept by size and change time; one read handed to the parser |
| Cooked files of old keys stay in the cooked data folder until it is deleted | `FCook::CookModel` | a clean of files no model uses, with packaging (R.67) |
| Cooked data is shared only through a folder (`MOON_COOKED_DATA`), not over the network | `FCookedFile::GetDirectory` | a shared cache server, for a team |
| The two cook golden tests hash exact float output (node places, tangents, image blocks); only the Linux build has been checked, and another C library's math could give other bits with no change to the import | `CookedFileTests`, `CookTests` | a run of both on the Windows (MinGW) build, or hashing values rounded to a fixed precision if they differ |
| A model read with its images opens and parses its file twice in one job, once for its data and once for its images | `MAssetLoader::StartRead` | one parse that hands back both |
| Meshes clicked in the Content Browser or picked in the viewport keep their data until the next scene loads | `MAssetLoader::ReleaseUnused` | release by a memory budget or after a while unused |
| A model read from its source makes its images' smaller sizes on the CPU at each load | `FImages::MakeMips` | `asset.cook` after changing it; cooked models bring them ready |
| A cut-out's smaller sizes keep coverage for one cutoff, so a base color image that two cut-outs share with different cutoffs is decoded and stored twice | `FImages::KeepCoverage` | one copy, if a model ever does this at scale |
| Smaller sizes average each 2x2 block (3 pixels on an odd side), which blurs a little more than a wider filter | `FImages::MakeMips` | a wider filter, once sizes are made on import |
| Textures take up to 16 samples along a slanted view on every GPU | `MVulkanDevice::CreateSamplers` | a quality setting |
| Every size of a texture loads with it; none streams in by distance | `MRenderAssets::LoadTexture`, `MRenderer::CreateTexture` | texture streaming, when memory runs short |
| Images stored as text inside a .gltf file (`data:` addresses) are not read; they draw white, with a warning | `FGltfFile::ReadImage` | a base64 decoder |
| A 16-bit color image is read at 8 bits; 16 bits are kept only for gray height maps on the CPU | `FImageFile::Load` | 16-bit textures on the GPU, if a sample needs them |
| A part's entity is clicked, framed and outlined by its box, not its triangles: the mesh's tree of boxes holds only the body | `FViewportScene::TraceMeshes`, `FMeshes::Finish` | a tree of boxes per part |
| A part's simpler levels switch at the distances the body's levels give, since only the body's level-of-detail errors are measured | `FMeshes::EstimateLodErrors` | errors per part, if a part's levels pop |
| A node's place in the mesh is exact only while the nodes above it have even scale; import warns otherwise | `FMeshes::GetNodeTransform` | full matrices per node |
| The CPU data of meshes is freed only when a scene loads | `MAssetLoader::ReleaseUnused` | a scene that holds the assets it uses |
| Auto exposure puts the scene's average at 0.18, so an auto-exposed EV reads 0.79 stops below a light meter's; manual EV values follow the meter | `Exposure.slang` | a choice between the two calibrations, or a compensation default |
| Front faces are taken as counterclockwise, which holds for imported glTF because its axis change mirrors and the view mirrors back; a mesh made another way with the other winding is lit from behind | `FVulkanPipelines::CreateGraphics` | the winding stored with each mesh at import |
| Glass and other see-through materials draw as cut-outs: a glTF BLEND material imports as MASK at 0.5, with a warning | `FGltfFile::AddMaterials` | a translucent pass after the opaque one, sorted back to front, with its own lighting |
| Cells share one image with no padding, so smaller mip sizes and the wrap at the edges mix neighboring cells into each other | `Mesh.slang` | reads clamped to the cell, inset by half a texel of the mip read, or a padded atlas made at import |
| A material reads only the first texture coordinates and no texture transforms; the importer warns when a file uses either | `FGltfFile::AddMaterials`, `Mesh.slang` | a second coordinate in the attribute stream and a transform per image slot in the material buffer |
| Normal images sparkle on shiny surfaces far away, since mipmaps average the normals but not their spread | `FImage` mipmaps, `Mesh.slang` | roughness widened from the normal mipmap's length, or a roughness mipmap made from the normals when importing |
| A material is fixed once its mesh loads: changing it means loading the mesh again | `MVulkanDevice::AllocateMesh` | material assets of their own, written to their slot in the material buffer when edited |
| A mesh's GPU upload waits for the GPU on the main thread | `MVulkanDevice::UploadMesh` | uploads on a transfer queue |
| Point and spot lights are points: a highlight on a smooth surface stays a pin-prick however big the lamp | `Lighting.slang` | a source radius that widens the highlight and softens the light up close |
| Point and spot lights cast no shadows | `Lighting.slang` | shadow maps for a few lights per view (R.47) |
| Every lit pixel walks the view's whole list of up to 32 lights, near them or not | `Lighting.slang`, `FLightCulling` | a light grid per view (R.48) |
| Only the brightest sun and the brightest sky light light the scene, besides point and spot lights; the sky light is one even sky over one even ground, unshadowed | `FRenderFrames::AddLights`, `Lighting.slang` | the sky light from the atmosphere (Phase 6); the ground's color from the terrain (R.27); sky occlusion |
| Exposure is measured from 1024 points of the image | `Exposure.slang` | a histogram of the whole image |
| AgX is built from its description with our own constants, not matched to other tools | `Tonemap.slang` | a check against reference images |
| Occlusion culling is for the cameras only: shadow cascades draw every caster in their slice, hidden or not | `FVulkanCulling`, `Cull.slang` | a pyramid per cascade from last frame's map, or casters culled by what the camera can see |
| Occlusion culling tests the box around a copy's bounding sphere, projected corner by corner, against at most four pyramid texels; long thin meshes and spheres seen up close are kept more often than they need be | `Cull.slang IsOccluded` | a tighter screen rectangle for spheres, or a test against the mesh's own box |
| Shadow casters are culled per cascade on the GPU by the cascade's box, with the side toward the sun left open; a caster far toward the sun is drawn into every cascade it crosses | `FVulkanCulling::MakeShadowView`, `Cull.slang` | culling against each cascade's slice of the view swept toward the sun, and draw lists that skip empty cascades (R.37) |
| The shadow map is one 2x2 atlas of 32-bit depth that every view draws into in turn; each perspective view keeps one more map of its own for its far cascade | `FVulkanShadows::ReserveShadowMap`, `FVulkanViewState::CachedMap` | 16-bit depth; one kept map per scene instead of per view, once views share a scene |
| Casters in front of a cascade's near plane are flattened onto it in the vertex shader, which can stretch a large triangle that crosses it | `Shadow.slang` | depth clamp (a device feature), or a near plane fitted to the casters |
| Shadow filtering is a fixed 3x3 of hardware comparisons; soft shadows do not widen with distance from the caster | `Mesh.slang` | a Poisson or PCSS filter, with a blue-noise rotation |
| Cascade blending samples two cascades in the blend band, with no dithering | `Mesh.slang` | a dithered pick of one cascade |
| The view-space fade uses the distance along the view, so turning the camera moves where shadows end | `Mesh.slang` | fade by the cascade's sphere |
| The orthographic camera's cascades are cut by twice the distance along the view, a guess at what a top-down view needs | `FShadowCascades::Build`, `Mesh.slang` | cascades fitted to the visible box of an orthographic view |
| The false-color ramp is written twice: in C++ for the legend and in the tonemapper | `FRenderViews`, `Tonemap.slang` | one table the shader reads from a buffer |
| The tonemap's four ways of showing the image are numbered twice, in C++ and in the shader, with nothing checking they agree (the debug modes have a test) | `ETonemapMode`, `Tonemap.slang` | one shared numbering, or a test as the debug modes have |
| Wireframe draws every edge, front and back, since nothing fills depth first | `MVulkanScenePipelines` wire pipeline | a depth-only fill before the lines, or lines tested against the lit depth |
| `Render.VisibleInstances` has no test of its own; only the frozen-culling picture shows culling at work | `FVulkanCulling::ReadCounts` | a headless engine test that draws a scene with known kept and culled meshes and reads the counter |
| The brightness probe reads one pixel, a frame or two late, and only the last scene drawn into each target | `FVulkanPostProcess::ReadProbe` | an averaged area, and a probe per request |
| Bloom has fixed weights: no threshold, no lens dirt, the same spread at every resolution | `Bloom.slang`, `FVulkanPostProcess::RecordBloom` | a per-level radius, set from the camera |
| The first bloom step damps bright pixels by their brightness (a "Karis average"), which also darkens a small bright lamp's glow a little | `Bloom.slang` | measure against a reference and keep it only on the first level |
| Bloom images are separate images per level, made per view | `FVulkanPostProcess::ReserveBloom` | one image with mips, shared memory between views |
| Golden images are compared on the GPU and driver of the machine that stored them; another GPU may differ by more than the tolerance | `Tests/Golden`, `FGoldenImages::Compare` | references per GPU vendor, or a perceptual comparison |
| A captured frame waits only for meshes and textures, up to 60 seconds, not for anything else that loads | `MApplication::Run` | a "ready" state each system reports |
| The light probe, legend and golden capture are drawn into the window's frame, so a capture includes the UI over the game | `MFrameCapture::Capture` | capture the game's picture before the UI |
| The kept far cascade draws one rectangle around every changed region, so two small changes far apart redraw the space between them | `FShadowCascades::GetRegionArea` | a scissored draw per group of changed regions |
| The camera stepping into the kept far cascade's next cell or the origin moving redraws the whole map | `FVulkanShadows::Plan` | a kept map scrolled by a copy |
| A caster counts as moving lately for a fixed 8 frames after its last move, counted in drawn frames, not steps, so the window shrinks as the frame rate rises; a caster that moves once every 9 frames or more redraws its regions each time | `MInstanceScene::MovingWindow` | a window in time, or one per scene, if a game shows it |
| The kept far cascade's still casters pick their level of detail by one texel of error in its map, so far away a mesh may shadow itself at another level than it shows: a lower level can poke through or leave gaps in its own surface | the kept far cascade's culling view in `FVulkanCulling::MakeShadowView` | the camera's level for casters near the cascade's split, if a game shows the mismatch |
| Outpost's `-Crates=10000` crates never fall asleep in a 10-second run (`Physics3D.AwakeBodies` stays at 10,007), so every crate is re-sent and drawn as a moving caster each frame, and the fixed steps take 9 ms | measured in the last rendering pass; the renderer handles it, physics owns why they stay awake | a look at why piled crates keep waking each other |
| The kept far map is copied whole into the shared map every frame it is kept, 16 MB at 2048² | `FVulkanShadows::RecordKeptCascade` | copy only the regions that changed, into a tile the views do not share, if `GPU.Shadows.Copy` shows up |
| A sun that turns in steps more often than once a second is not rounded, and its far cascade is drawn every frame | `FVulkanShadows::KeepFarCascade` | none planned: a day-night cycle that fast needs no kept map |
| Scratch images (light, depth, bloom) are shared only by views of the same size | `MVulkanScene::FindImages` | short-lived images sharing memory in a render graph (R.35) |
| An editor pane that is resized starts its exposure again from a sunny day's | `MVulkanScene::FindView` | view keys that do not change with the pane's target |
| Mesh pages never shrink or merge; freed ranges are reused only by meshes that fit them | `MVulkanDevice::AllocateMesh` | moving meshes between pages when a page empties |
| The Vulkan device and frames still copy bytes with `std::memcpy` and read the steady clock with `std::chrono` | `MVulkanDeviceMemory.cpp`, `MVulkanDeviceMeshes.cpp`, `MVulkanFrames.cpp`, `MVulkanDevice::GetTraceOffset`; Core's memory and system-clock libraries are not merged yet | `FMemory::Copy` and the system clock library once the Core cleanup merges |
| 3D lines, points and billboards draw in display colors under the sprites, over the tonemapped picture, with a fixed pull toward the eye against the depth | `Shapes.slang`, `FVulkanShapes` | lit shapes drawn in the scene pass |
| Billboards are sized only in centimeters | `MRenderer::DrawBillboard` | an option for a size in pixels, for editor icons |
| The Shadow Regions view shows only the regions drawn this frame, so a short change flickers past | `FragmentDebug`, `FVulkanShadows::Plan` | each region's last drawn frame kept and faded over a second |
| Sprites have no Mip Levels, Lighting, Instances, Moved or shadow views; they draw as usual in those modes | `MRenderer::GetViewColor` | a debug entry in the sprite shader, once sprites are lit |
| A tested shape is hidden behind surfaces, not shown dimmed through them | `EDepthTest` | a Dimmed mode drawn twice, faint where hidden |
| The shared shadow atlas only grows: one view that once asks for 4096 texels keeps an 8192 by 8192 atlas (256 MB) until the program ends | `FVulkanShadows::ReserveShadowMap` | shrink it when no view has needed its size for a while |
| A view whose kept far map cannot be made, for want of GPU memory, draws its far cascade every frame until the view is closed | `FVulkanShadows::KeepFarCascade` | try again when memory is freed |
| While the far cascade is kept, the sun is rounded to a tenth of a degree, and to straight up or down within half a degree of either | `FShadowCascades::GetSunDirection` | none planned: the error stays under half a degree |
| No golden image tests on-top lines, `DrawPoint3D` or `DrawBillboard`: only the depth-tested lines of `show lights` are pictured, the rest checked by smoke runs and editor screenshots | `Tests/Golden` | a golden scene whose `-Exec` draws each of them over a mesh |
| Timed debug shapes stay where they were drawn when the origin moves | `MDebugDraw` | shapes that move with the origin |
| The entity handle's templates are defined in the world's header: a file that uses them without it links in Debug and fails only in Shipping | `MEntity.h`, `MWorld.h` | the definitions reachable from the handle's own header |
| A scene file does not keep the world's origin; a game that saves far away saves its own | `FScene` | an origin in the scene settings |
| Worker threads show as "Thread N" | `FInsightsStats::GetThreadName` | name threads when they start |
| Picking tests every mesh's box, one by one | `FViewportScene::TraceMeshes` | a bounding volume tree, shared with the GPU culling of 5.5 |
| Sprites always draw over meshes in the editor's view | `SViewportPanel::RenderPane` | sprites drawn in the 3D scene with depth |
| Of the viewport's world writers only the floor rule and the camera written from the view are tested. Untested: Snap to Floor's lines, which leave out the selection and its children; the piloted camera; the transform lines an edit writes to History; the shortcut hold lapsing; the fly speed read from and saved to the editor's settings; input read from the canvas. The editor's tests cannot make an editor or step its frames | `FViewportEdits`, `MEditor::HoldShortcuts`, `SViewportPanel` | an editor test harness that opens a world and steps frames headless |
| A selected camera's frustum assumes a 16:9 picture | `FViewportScene::AddSelectionLines` | the game's aspect ratio in the project settings |
| The badges are painted in code from circles, boxes and lines; the icon font has no sun, cloud or camera | `FViewportBadges::MakeBadgeImage` | the glyphs added to the icon font, or badge images among the editor's assets |
| The viewport's badges and dots walk the whole world every frame, changed or not: 0.85 ms on Outpost's 21,202 entities | `FViewport::GetMarks` | made again only when the world's change list, the selection or what the editor hides changes |
| A badge inside its own lamp's mesh is hidden in perspective, unless its entity is the main selection | `SViewportPanel::DrawSceneOverlay` | a depth slack per mark, in the spare field of the mark the renderer uploads |
| Holding the mouse was built from the platform layer's documentation and checked only headless: the cursor put back on release, the UI kept from the held motion, and the cursor shape left alone were not tried by hand on Wayland, X11 or Windows | `MWindow::HoldMouse`, `MInput::PollEvents` | try each by hand and keep only the steps a platform needs |
| In the editor's view, sprites are 2D drawing over the scene, so they always cover meshes and the marks that test depth | `SViewportPanel::RenderPane` | sprites drawn in the scene with depth |
| Snap to Floor sends five lines straight down from the top of the selection's box, rather than sweeping its shape | `FViewportEdits::FindFloor` | a sweep of the selection's shape against the meshes under it |
| Snap to Floor starts its lines a centimeter above the selection's box, so a surface beside the box that reaches above its bottom (a table it sits half inside) wins over the floor below; a box more than a centimeter under the ground finds no ground | `FViewportEdits::FindFloor` | a sweep of the selection's shape, starting from where it stands |
| The editor's mesh traces are timed in Insights but have no count and no view of their own | `FViewportScene::TraceMeshes` | a "mesh traces per frame" counter and view in the engine-wide view registry |
| F and Snap to Floor wait while the selection has a mesh not loaded and any asset is still loading, since the asset manager cannot say whether one mesh is on its way or failed | `FViewportScene::GetEntityBounds` | a per-mesh loading state from the asset manager |
| Tracing in the editor's view sees only static meshes with a glTF file: procedural and terrain surfaces are missed, and the first trace of a mesh waits on the main thread for the loader to read its data | `FViewportScene::TraceMeshes`, `FViewportScene::GetPickData` | the depth under the mouse read back for the orbit's point and the place point |
| Piloting matches the camera's vertical field of view only, not its near clip or the game's frame and aspect | `FViewportEdits::Pilot` | the near clip in the editor's scene view, and the game's aspect from its settings for a letterbox |
| A piloted camera loses its roll | `FViewportEdits::WriteCamera` | a view camera that can roll |
| The cursor is not hidden or held in place while flying or orbiting, and the mouse's motion stops at the window's edge | `FViewportNavigation::Navigate` | relative mouse motion and a cursor lock in the engine's input, shared with the game's free camera |
| A double-click in the Content Browser places the asset at the view's target on the ground plane, not on the surface there | `FContentBrowser`, `MEditor::GetViewCenter` | the place point under the middle of the view |
| The viewport panel swaps the current pane's camera in and out of its data | `FViewport::SelectPane` | viewport functions that take the pane they work on |
| The gizmo's drag writes transforms directly each frame, and brings every transform of the world up to date | `FViewportEdits::UpdateDrag` | change tracking in the world |
| The viewport's overlay (badges, frames, the gizmo) is drawn as 2D lines by the UI | `FViewport::GetOverlay` | depth-tested lines and shapes in the renderer |
| The same parsing and text in several places | `--location`, the clipboard header, build progress | one parser and one constant each |
| Moon Miner's look is constants: stars, arrow | `MMoonMinerGame.h` | reflected fields on the View component |
| Scattered meshes are one entity each, so Outpost's 21,000 rocks cost 21,000 entities, and their transforms are gathered and written to the GPU every frame: 100,000 rocks run at about 20 frames a second | `MScatter` | a static instance list per mesh kind (R.61) |
| The sky light's lit ground lights the underside of the far Earth as it lights the base's walls | `Lighting.slang` | a sky light that is limited to a region, or a per-mesh "no sky light" flag |
| Outpost's scene was written by a script outside the repository, which turns a layout in meters into one object file each, because the editor has no 3D view to place things in | `Content/Scenes/Outpost` | the 3D editor view (5.8): placing, snapping to the ground, and saving from there |
| Outpost's small rocks have no collision; a scatter kind that collides makes an entity with a hull collider per mesh | `MScatter` | hulls for them, once many static hulls are measured |
| Cargo that a bay holds at the start is told apart as stock by the bay's touches in the first physics step, so the hangar's own crate stack does not count | `MCargoDelivery::Deliver` | a per-instance override that takes Cargo off a placed prefab, or a sensor query of what overlaps it now |
| The compass strip is drawn in code | `SOutpostHud::DrawCompass` | a widget that scrolls a strip of ticks and labels with the heading |
| Outpost's HUD messages are worded in code | `SOutpostHud::Draw` | message nodes in `Hud.widget`, shown by flags |
| Sensors do not notice height fields: Box3D asserts when it tests a sensor against one | `MPhysics3D::MakeShape` | a Box3D release that tests sensors against height fields and meshes |
| A hull with too many edges for Box3D (255 half edges) is made again with half the corners, down to 8 | `FBox3D::MakeHull` | hulls simplified to the limit, so detail goes where the shape needs it |
| Moon Miner's HUD messages are worded in code | `MMoonMinerGame.cpp` | message nodes in `Hud.widget`, shown by flags |
| A game that places no free camera cannot fly one from the console | `MFreeCamera` | a tool camera that runs in real time, leaves the game's own camera alone, goes away when switched off, and is refused in benchmark and golden-image runs |
| The free camera moves in game time: `slomo` slows it and a paused world stops it | `MFreeCamera::OnUpdate` | real time for cameras that tools fly |
| The free camera moves once a frame, not in fixed steps, so where it ends up, and the origin shifts that follow it, depend on frame timing and a run does not repeat exactly | `MFreeCamera::OnUpdate` | fixed-step flight blended between steps, if replays or benchmarks ever fly it |
| The free camera moves its own place: under a turned parent, lifting is not straight up, and children of the camera blend from their last place behind it | `MFreeCamera::OnUpdate` | flight in world space that teleports the camera's children too |
| The free camera's flight, and its taking up a turn that other code gave the camera, have no automated test, as a test cannot hold a key down on `MInput` | `FreeCameraTests.cpp` | scripted key input for tests and automated runs |
| A widget that follows a point is not kept inside the screen, so Moon Miner's arrow to the base stays code | `FWidgetLayout::Arrange`, `MMoonMinerGame::DrawBaseArrow` | an option that keeps a followed widget at the screen's edge and turns it toward its point |
| A style file cannot name a color of the same file, so Outpost's bay marker repeats the cargo color as a literal | `FWidgetFile::ParseStyles`, `Outpost.style` | styles that take a named color, with an alpha of their own |
| A widget follows one point, so many markers, such as one over each crate, need a node each | `FWidgetNode::Follow` | widgets repeated for each bound point of a list, with a count limit and a fade by distance |
| The view commands `show`, `camera`, `exposure` and `slomo` are registered by the application's `FEngineCommands`, the `stat` commands by the developer console | `FEngineCommands::Register`, `FDeveloperConsole::Start` | the view commands gathered in the developer console |
| Sprites and the HUD see an orthographic camera through the scene's plane, meshes through the camera's own turn | `FRenderFrames::GetPlaneView`, `MRenderer::StartScene` | one orthographic convention for sprites and meshes |
| The editor's play pane rings the selection only when the game's camera is flat; through a perspective camera the selection shows no marker | `FViewport::GetPlaySelection` | a ring drawn around the selection's projected place |
| Build files sit beside the sources: on an NTFS drive under Linux, touching one Outpost file and building the game takes about 1.2 s against 0.6 s on btrfs, with stalls of several seconds while other builds write | `Engine/Build.sh` | a build-root option that puts `Intermediate/` and `Binaries/` on another drive |
| lld and thin static libraries are not tried with MinGW on Windows yet | `EngineSettings.cmake` | a Windows build that checks both, or turns them off there |
| A `Tests/` folder made later is found by a glob the build checks again each time; no test checks it, since one would have to read the build tool's own files | `_engine_add_module_tests` | none planned: the glob is one line |
| The fast linker's gain is measured by hand only: touching one Outpost file and building the game takes under a second with lld, about six seconds with the default linker; no test notices when the linker is not found, as it is used only when installed | `EngineSettings.cmake` | a timed one-file rebuild in the benchmark runs |
| Debug shapes that a game adds in its `OnFixedUpdate` without a lifetime never show: the world's step that follows clears them before the frame is drawn, so Outpost's `show outpost.route` draws nothing | `MApplication::Run`, `MDebugDraw::OnFixedUpdate` | clear the shapes of the last step before the game's step, not inside the world's |
| A change list cannot be stopped: it lives as long as its world, and every component change loops over all lists, so only subsystems start them, once | `MWorld::WatchChanges` | a way to stop a list, once something needs a short-lived one |
| Behaviors do not run in an editor's world; only registered subsystems do | `MWorld::EditUpdate` | a behavior flag for the editor, when a tool needs one |
| Units are text next to a number, with no conversion between cm, m and km | `FPropertyInfo::Units` | unit-aware fields |
| An edit condition reads one sibling property | `FReflection::IsConditionMet` | conditions with and, or and numbers |
| A prefab instance that changes one element of a list saves the whole list | `FPropertyText::WriteDifferences` | per-element overrides |
| Data files other than the game settings are edited as text, and asset pickers cannot tell data files apart by their struct | Project Settings, `FProperties` | a typed data-file asset (R.6, Phase 6.8 presets) |
| Outpost keeps a Fallback Start in its game settings, because its scene has no Player Start | `FOutpostGameSettings` | a Player Start in the scene (R.29) |
| Camera and light fields have no edit conditions, and most engine numbers no units | `FCameraComponent`, the light components | one pass over the merged tree with R.13 and R.16 |
| Generated entities suit moderate counts: one entity per scattered rock | `FGeneratedComponent`, `MScatter` | one entity with an instance list for large scatters (R.61) |
| When nearly every transform moves in a step, updating only what changed costs more than the full pass did: 1.41 ms against 0.97 ms for 20,000 transforms | `MWorld::UpdateWorldTransforms` | a full pass when most transforms are listed, once real scenes are measured |
| The asset viewer shows meshes only: no textures or flipbooks, and no normals or vertices views | `FAssetViewer::Open` | a viewer per kind when a tool needs one |
| The asset viewer's report has no texture memory | `FContentBrowser::DescribeMesh` | the cooked sizes of R.31 |
| Sockets are a toggle of the asset viewer only: no `show` view draws them on meshes in the viewport or in a game | `FAssetViewer::GetShapes` | an engine view of the shown meshes' sockets, if wanted |
| The asset viewer holds a whole `FViewportData` (panes, tool, drag, drop preview) but uses only its camera, picture size and navigation flags | `FAssetViewerData::View` | navigation that takes only the camera and its flags |
| The empty-scene path has no GPU golden test: no project draws 3D lines over sprites in a scene without meshes | `MVulkanScene::RecordEmpty` | a Sandbox scene with a sprite under one depth-tested and one on-top line, and its golden image |
| The art's collision pieces are drawn as their own triangles; physics collides on their hull, or a fitted ball or capsule, which can differ for a piece that is not convex or not round enough | `FPhysics3DDebug::AddMeshDataCollision` | the fitting shared between physics and the drawing |
| `show colliders` on Outpost draws about 1.29 million lines a frame (every scattered rock's collision): 5 frames a second and 20 ms of `GPU.Scene`, the same as before marks moved | `FPhysics3DDebug::AddColliderShapes` | colliders drawn only near the eye, or a cap with an even share, as mesh collision has |
| A terrain keeps each chunk's CPU mesh and box tree for picking and rays: 31 MB for Outpost's 513 by 513 heights, against 8.1 MB for the 149,500-triangle mesh it replaced | `MTerrain`, `FTerrainChunks` | rays marched over the height image, dropping the CPU copies |
| A terrain chunk's level of detail is held to its worst error, so a chunk with one crater rim stays at its full level; at 1 pixel, Outpost's ground within 200 m draws its full 557,000 triangles | `FTerrainChunks::Build` | smaller chunks, or levels that keep detail where the ground bends |
| Images that materials name as assets stay loaded while the program runs and do not reload when their files change; restart to see a new layer image | `MRenderAssets::RequestMeshTextures` | reload in place, giving the meshes that name them new texture indices |
| Outpost's terrain has one layer, regolith; `Terrain.py` writes no weights, color map or second layer, since a rock layer on the slopes would change the golden look | `Terrain.py`, Outpost's Terrain object | rock art and a slope weights image, with the golden image made again |
| A layer's normal map on a mesh without tangents tilts along the texture coordinates' screen-space change, which flickers slightly on far, thin triangles | `TiltedNormal` in `Mesh.slang` | tangents made with the chunks, if it shows |
| glTF levels of detail get their error from rays along corners' normals, both ways between each level and the full mesh, from at most 4096 corners a run: a spike between the sampled corners is missed | `FMeshes::EstimateLodErrors` | errors written by the art tool |
| A terrain's collider is made again, with a copy of the heights, at every frame of a hole area's drag; not measured yet | `MTerrain::Make` | a measure on Outpost's 513 by 513 heights, then the collider made again only when the drag ends |
| The same seed places the same meshes only on one platform: slopes, sizes and noise go through the C library's `acos`, `pow` and `sin`, which differ between Linux and Windows in the last bit | `FScatterRules` | the engine's own math for these functions |
| A mesh loaded at once waits on the main thread for the images its materials name; the wait shows as the `Assets.WaitMeshImages` zone and is not measured yet | `MRenderAssets::LoadMesh` | a measure on a layered terrain's first load, or loading through the waiting list |
| Nothing tests the level-of-detail plumbing on the GPU side: the matching of levels to runs in `CreateMesh`, and the per-level draws and visible list in `WriteDraws` | `MRenderer::CreateMesh`, `FVulkanSceneDraws::WriteDraws` | a renderer made without a window for tests |
| A scatter works out every cell again at every frame of a drag that touches it: about 45 ms for Outpost's 21,000 rocks; only the meshes whose cell changed are touched | `MScatter::Refresh` | only the cells near the change, from the old and new bounds of what moved |
| A terrain chunk with a hole keeps only its full level of detail | `FTerrainChunks::Build` | simpler levels that keep the hole's cells out |
| A hole's edge follows whole cells of the height image, so it is jagged at about a meter in Outpost | `FTerrainChunks::MakeHoles` | a rim mesh made by the art around each hole |
| A terrain has one weights image for its four layers | `FTerrainComponent::LayerWeights` | more layers, with a second weights image |
| The scatter's falloff is a fraction of its half size and rounds the area, while an area's falloff is in centimeters | `FScatterComponent::Falloff` | one falloff in centimeters, with a round or square shape (R.63) |
| Physics and flipbooks compare values before `Edit`, so that bodies at rest and unchanged sprites are not listed; other writers mark whatever they touch | `MPhysics2D::WriteToEntities`, `MPhysics3D::WriteToEntities`, `MFlipbooks::ShowFrames` | a habit, or a helper, of writing only what differs |
| The job system has no Insights counter: how many batches ran, on which threads, and how long waits spun is seen only from the zones on the worker tracks | `MJobSystem` | per-frame counters for batches run by workers, batches run by waiting threads, and time spent spinning in a wait |
| Actions are worked out once a frame, so a press read in a fixed step is seen by every step of its frame and missed in a frame with no step, and a key pressed and let go between two frames is never seen | `MInputActions::Update`, `MInput::UpdateActions` | presses and releases counted from the window's events and kept until the next fixed step reads them |
| Any changed `.prefab`, `.scene` or `.toml` file makes the prefab library forget every prefab it read | `MApplication` frame (`Prefabs->Forget`), `MPrefabLibrary::Forget` | forgetting only the changed prefab and the prefabs that nest it |
| A placed sound's side is baked into a stereo copy of its samples when it starts and at each loop repeat, so a moving loop changes side only when it repeats, and each start copies the whole sound | `MAudio::PlaceSamples` | a mixer of our own that applies each voice's speaker gains as it mixes |
| GameUI depends on Rendering for widget images, so the GameUI tests link the renderer | `MWidgetScreen`, the GameUI module | GameUI taking a texture handle through the UI painter |
| The tweens subsystem lives in the World module but is registered by the Application module's startup class, so the Late group keeps its order: flipbooks, tweens, sound player | `MApplicationModule::Startup` | a World startup class, once the order within a tick group is set by declared dependencies rather than by registration order |
| Three hand-written FNV-1a string hashes, two with a mistyped offset that the colors now depend on | `FInsightsStats::GetZoneColor`, `FProjectBrowser::GetTileColor`, `FMeshes::GetPartKey` | one `FHash::String` in Core; the colors change once |
| Byte copies go through `std::memcpy` in 17 source files, the GPU's mapped memory included, because Core has no copy of its own | the renderer, the asset loader, Core | a Core memory library with copy, move and zero, and every caller moved to it |
| The GPU clock is matched to the trace clock through the absolute steady clock, read with `std::chrono` beside `FTrace::Now`, which counts from its own start | `MVulkanDevice::GetTraceOffset` | the trace clock giving its start on the steady clock |
| The renderer's public API takes and keeps the UI library's `ImDrawData` | `MRenderer::RenderUI` | a plain UI draw list of engine types that the UI layer fills |
| The instance scene's primitive flags and batch states are loose `uint32` and `uint8` constants, each with its own "mirrored" bit, since Core has no bit-flag enums and the shaders read the same bits | `MInstanceScene::Flag*`, `MInstanceScene::State*` | one E-enum of bit flags per record, once Core has bit-flag enum operators |
| The part boxes view reads the world while drawing, the one view that does: only the renderer's loader holds the meshes' parts, which the frame builder cannot reach | `MWorldRenderer::DrawPartBoxes` | the frame builder adding the boxes as debug shapes, once it can read mesh data |
| Tests that wait for a worker or a file change sleep with `std::this_thread::sleep_for` directly | `ShaderReloaderTests`, `FileWatcherTests`, `JobsTests`, `AudioTests` | `FSystem::Sleep`, which the tests and the job system share |
| `clang-format` closes a lambda written as a call argument with `} });` and indents its body from the call, so code with a multi-line lambda names it in a local first | `.clang-format` (`AllowShortLambdasOnASingleLine`, `LambdaBodyIndentation`) | settings that keep the closer on its own line, then every file formatted again |
| The scene document's header includes the command list only so its many users get it for free | `MSceneDocument.h` | each user including `Commands/MCommands.h` itself |
