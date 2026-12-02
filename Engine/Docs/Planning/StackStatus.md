# Stack status

A checklist of the whole engine stack: every piece, whether it is built, and how far it reaches. The [roadmap](EngineGuide.md#14-roadmap) says what comes next in order; the [Backlog](Backlog.md) and the [Feature Catalogue](Research/FeatureCatalogue.md) hold the work that waits. Last checked against the docs and the source on 2026-12-01.

## How to read it

Each line is one piece of the stack.

- **[x]** means the piece is built and in the code. **[ ]** means it is not built yet, or only part of it is.
- After the name come four short columns:
  - **engine:** the piece exists in an engine module (yes, partial, no).
  - **editor:** the editor (`<Project>Editor`) uses or shows it (yes, partial, no, or n/a when it has no place there).
  - **Moon Miner:** the example game uses it (yes, partial, no, n/a). Moon Miner is meant to use every engine feature, so a "no" here is work for [roadmap step 4](EngineGuide.md#14-roadmap).
  - **docs:** the Reference page or guide that explains it, or "none".
- "unverified" means the docs or the code do not settle it, so the box stays empty.

## Core

- [x] **Engine types** (`TArray`, `FString`, `TMap`, `TSet`, `TOptional`, `TUniquePtr`, `TSharedPtr`, `TFunction`, `TResult`) · engine: yes · editor: yes · Moon Miner: yes · docs: [Core Types](../Reference/CoreTypes.md)
- [x] **Logging** (`FLog`) · engine: yes · editor: yes (Output Log) · Moon Miner: yes · docs: [Core Utilities](../Reference/CoreUtilities.md#logging)
- [x] **Checks and results** (`ENGINE_CHECK`, `TResult`, `FError`) · engine: yes · editor: yes · Moon Miner: yes · docs: [Core Utilities](../Reference/CoreUtilities.md#errors-and-checks)
- [x] **Files and paths** (`FPath`, `FFileSystem`) · engine: yes · editor: yes · Moon Miner: through the asset manager · docs: [Core Utilities](../Reference/CoreUtilities.md#files-and-paths)
- [x] **GUIDs** (`FGuid`) · engine: yes · editor: yes · Moon Miner: through asset and entity ids · docs: [Core Utilities](../Reference/CoreUtilities.md#guids-fguid)
- [x] **Command line** (`MCommandLine`) · engine: yes · editor: yes · Moon Miner: yes (`-Play`, `-Seed`, `-Autopilot`) · docs: [Core Utilities](../Reference/CoreUtilities.md#command-line-mcommandline)
- [x] **Threading basics** (atomics, mutex) · engine: yes · editor: yes (build processes) · Moon Miner: no · docs: [Core Utilities](../Reference/CoreUtilities.md#threading)
- [x] **Math** (`FVector2`, `FVector`, `FQuat`, `FRotator`, `FTransform`, `FColor`, `FMath`) · engine: yes · editor: yes (gizmos) · Moon Miner: yes · docs: [Core Utilities](../Reference/CoreUtilities.md#math)
- [x] **Seeded random numbers** (`MRandomStream`) · engine: yes · editor: n/a · Moon Miner: yes (rocks, debris, stars) · docs: [Core Utilities](../Reference/CoreUtilities.md#mrandomstream)
- [x] **Layered settings** (`MSettings`) · engine: yes · editor: yes (Project Settings) · Moon Miner: partial (reads the engine's settings, registers none of its own) · docs: [Settings](../Reference/Settings.md)
- [x] **Trace capture** (`FTrace`, `ENGINE_TRACE_*`) · engine: yes · editor: yes (Insights panel) · Moon Miner: yes (three draw zones) · docs: [Core Utilities](../Reference/CoreUtilities.md#profiling-ftrace)
- [x] **Job system** (`MJobSystem`): physics and texture loading run on it · engine: yes · editor: yes · Moon Miner: yes, through the physics · docs: [Core utilities](../Reference/CoreUtilities.md#jobs-mjobsystem)
- [/] **Allocation tracking** for the memory profiler · engine: no · editor: no · Moon Miner: no · docs: [Insights plan](Decisions/Insights.md#what-comes-next)

## Platform, window and input

- [x] **Window, events and the application loop** (SDL3) · engine: yes · editor: yes · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#mapplication)
- [x] **Fixed steps with interpolation** · engine: yes · editor: yes (Play, Pause, Step) · Moon Miner: yes (1/60 s steps) · docs: [Architecture](../Reference/Architecture.md#the-frame-loop)
- [x] **Keyboard and mouse** · engine: yes · editor: yes · Moon Miner: yes · docs: [Input](../Reference/Input.md#devices)
- [x] **Gamepad** (the first one connected) · engine: yes · editor: n/a · Moon Miner: yes · docs: [Input](../Reference/Input.md#devices)
- [x] **Input actions** (`.input` files, contexts, bindings, dead zones, hold triggers) · engine: yes · editor: partial (Input panel; no actions editor) · Moon Miner: yes · docs: [Input](../Reference/Input.md#the-input-file), [guide 10](../Guides/10-InputActions.md)
- [x] **Input panel** (live action values) · engine: yes · editor: yes (Tools → Input) · Moon Miner: yes (F1) · docs: [Input](../Reference/Input.md#the-input-panel)
- [ ] **Input actions editor** with a live test (InputActions board) · engine: n/a · editor: no · Moon Miner: no · docs: [Input](../Reference/Input.md#what-comes-next)
- [ ] **Players rebinding controls**, saved per player · engine: no · editor: no · Moon Miner: no · docs: [Backlog](Backlog.md#gameplay-and-input)
- [ ] **More than one gamepad** · engine: no · editor: n/a · Moon Miner: no · docs: [Backlog](Backlog.md#gameplay-and-input)
- [ ] **Mouse movement and wheel as action axes** · engine: no · editor: n/a · Moon Miner: no · docs: [Backlog](Backlog.md#gameplay-and-input)
- [x] **Platform services** (processes, file dialogs, shell, platform paths) · engine: yes · editor: yes (Build & Run, Import…) · Moon Miner: no · docs: [Engine Module](../Reference/EngineModule.md#platform-services)
- [x] **Automated runs** (`-ExitAfterFrames`, `-Screenshot`, scripted clicks) · engine: yes · editor: yes · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#automated-runs)
- [x] **Linux** (primary platform, GCC 16.2 with `-freflection`) · engine: yes · editor: yes · Moon Miner: yes · docs: [Engine Guide](EngineGuide.md#3-language-and-conventions)
- [ ] **Windows** (MSYS2 MinGW-w64 GCC, `Build.bat`) · unverified: an [open decision](EngineGuide.md#16-open-decisions), not tested · docs: [Engine Guide](EngineGuide.md#3-language-and-conventions)

## Build and projects

- [x] **Module build calls** (`engine_module`, `engine_program`, `engine_project`) · engine: yes · editor: yes · Moon Miner: yes · docs: [Build System](../Reference/BuildSystem.md#the-three-functions), [guide 7](../Guides/07-AddingAModule.md)
- [x] **Configurations and `Build.sh`** (Debug with sanitizers, Development, Shipping; `--test`, `--run`) · engine: yes · editor: yes (configuration menu) · Moon Miner: yes · docs: [Build System](../Reference/BuildSystem.md#buildsh)
- [x] **Pinned third-party libraries** (one file, version and hash each) · engine: yes · editor: n/a · Moon Miner: n/a · docs: [guide 8](../Guides/08-AddingAThirdPartyLibrary.md)
- [x] **Project files** (`.project`) · engine: yes · editor: yes (Project Settings → General) · Moon Miner: yes · docs: [Projects and the Launcher](../Reference/ProjectsAndLauncher.md#the-project-file)
- [x] **Templates** (Blank) · engine: yes · editor: n/a · Moon Miner: n/a · docs: [Projects and the Launcher](../Reference/ProjectsAndLauncher.md#templates)
- [ ] **More templates** (2D side view, 3D third person) · engine: no · editor: n/a · Moon Miner: n/a · docs: [Backlog](Backlog.md#tools)
- [x] **Launcher** (create, open, build, run; headless `-NewProject`) · engine: yes · editor: n/a (the Launcher opens the editor) · Moon Miner: yes (listed, built and run from it) · docs: [Projects and the Launcher](../Reference/ProjectsAndLauncher.md#the-launcher)
- [x] **Build & Run from the editor** (the ProjectBuild module) · engine: yes · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#building-and-running-the-game)
- [ ] **Splash screen** while a project loads · engine: no · editor: no · Moon Miner: n/a · docs: [Backlog](Backlog.md#tools)
- [ ] **Project screenshots as Launcher thumbnails** · engine: no · editor: n/a · Moon Miner: no · docs: [Backlog](Backlog.md#tools)
- [ ] **Plugins** (packages of optional modules with a descriptor) · engine: no · editor: no · Moon Miner: n/a · docs: [Engine Guide](EngineGuide.md#9-configuration-and-plugins), [catalogue](Research/FeatureCatalogue.md#plugins-and-extensions)
- [ ] **Project-less editor** · engine: no · editor: no · Moon Miner: n/a · docs: [Backlog](Backlog.md#kept-from-earlier-steps), [catalogue](Research/FeatureCatalogue.md#project-less-editor)

## UI layer

- [x] **Style tokens, fonts and icons** (`FUIStyle`, Inter, JetBrains Mono, Lucide) · engine: yes · editor: yes · Moon Miner: yes (debug panel) · docs: [UI](../Reference/UI.md#the-style)
- [x] **Core widgets** (`SUI`) · engine: yes · editor: yes · Moon Miner: yes (debug panel) · docs: [UI](../Reference/UI.md#widgets), [guide 5](../Guides/05-BuildingToolUI.md)
- [x] **Panel registry and docking** · engine: yes · editor: yes · Moon Miner: yes (its panel) · docs: [UI](../Reference/UI.md#panels-and-layouts)
- [x] **Layouts** (saved per user, presets, named layouts, tab menu) · engine: yes · editor: yes · Moon Miner: yes (overlay) · docs: [UI](../Reference/UI.md#layouts)
- [x] **Notifications and confirm dialogs** · engine: yes · editor: yes · Moon Miner: no · docs: [UI](../Reference/UI.md#feedback)
- [x] **Developer overlay** (F1: Stats, Output Log, Insights, a game's own panels) · engine: yes · editor: docked · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#the-developer-overlay)
- [x] **Menus built from commands** (titles, shortcuts, greyed with a reason) · engine: in the editor program, not the UI module · editor: yes · Moon Miner: n/a · docs: [Editor](../Reference/Editor.md#right-click-menus)
- [ ] **Menu extension points** (`FUIMenus::Extend`) · engine: no · editor: no · Moon Miner: n/a · docs: [UI Framework](Decisions/UIFramework.md#what-comes-next)
- [ ] **Background tasks with progress** (`FUITask`) · engine: no · editor: no · Moon Miner: n/a · docs: [UI Framework](Decisions/UIFramework.md#what-comes-next)
- [ ] **Step 1.5 exit test**: the layouts used in a long working session · engine: built, test pending · docs: [roadmap](EngineGuide.md#14-roadmap)
- [ ] **Keyboard focus order per panel** (accessibility) · engine: partial (scale and contrast only) · editor: partial · docs: [UI](../Reference/UI.md#keyboard-and-focus)
- [x] **Curve editor widget** · engine: yes (`FCurve`) · editor: yes (a Details field) · Moon Miner: yes (the view widens with speed) · docs: [Core utilities](../Reference/CoreUtilities.md#fcurve), [UI](../Reference/UI.md)
- [ ] **Node graph widget** · engine: no · editor: no · Moon Miner: n/a · docs: [catalogue](Research/FeatureCatalogue.md#node-graph-material-editor)

## World and gameplay framework

- [x] **World, entities and components** (`MWorld`, EnTT inside) · engine: yes · editor: yes (edit and play worlds) · Moon Miner: yes · docs: [World](../Reference/World.md#entities-and-components), [guide 11](../Guides/11-BuildingOnTheWorld.md)
- [x] **Behaviors and tick groups** (`MBehavior`, scripts stacked on entities) · engine: yes · editor: saved in scenes and prefabs, run in Play, edited in Details as plain blocks for now · Moon Miner: not yet (its rules are scene subsystems) · docs: [World](../Reference/World.md#behaviors-and-tick-groups)
- [x] **Subsystems** (`MSubsystem`, scene and session scope) · engine: yes · editor: yes · Moon Miner: yes (rules, look, sounds, best score) · docs: [World](../Reference/World.md#subsystems)
- [x] **Transforms and parents** · engine: yes · editor: yes (Outliner, gizmos) · Moon Miner: yes (ship and flame) · docs: [World](../Reference/World.md#transforms-and-parents)
- [x] **Sprite and camera components** · engine: yes · editor: yes · Moon Miner: yes · docs: [World](../Reference/World.md#drawing-sprites-and-cameras)
- [x] **Headless worlds for tests** · engine: yes · editor: n/a · Moon Miner: yes (rule tests, recorded runs) · docs: [World](../Reference/World.md#headless-worlds)
- [x] **Separate edit and play worlds** · engine: yes · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#two-worlds)
- [x] **Console and console variables** · engine: yes · editor: yes · Moon Miner: partial (uses the engine's commands, such as `show colliders`; registers none) · docs: [Engine Module](../Reference/EngineModule.md#the-console), [guide 9](../Guides/09-SettingsAndConsole.md)
- [ ] **Side-view plane** in drawing, physics and picking · engine: partial (scenes can choose it) · editor: no · Moon Miner: n/a (top-down) · docs: [Backlog](Backlog.md#engine-runtime)
- [ ] **One camera with a view and a projection** for 2D and 3D · engine: no (`FCamera2D` stands in) · editor: partial (the editor's own perspective view) · Moon Miner: no · docs: [World](../Reference/World.md#what-comes-next)
- [x] **Tween library** · engine: yes (`FEasing`, `MTweens`) · editor: no (the easing picker and timelines wait) · Moon Miner: yes (bank pulse, hit squash) · docs: [World](../Reference/World.md#tweens-mtweens)
- [ ] **AI: behavior trees and state machines** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#behavior-trees-and-state-machines)
- [ ] **Navigation and pathfinding** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#navigation-meshes-and-pathfinding)
- [ ] **Save games** · engine: partial (the `SaveGame` specifier and `bForSaveGame` writing exist; no save system) · Moon Miner: no · docs: [Reflection](../Reference/Reflection.md#specifiers), [catalogue](Research/FeatureCatalogue.md#save-games)
- [ ] **Localization** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#localization)
- [x] **Runtime UI / HUD** from data · engine: yes (`.widget` and `.style` assets, `MWidgetScreen`) · editor: no (the HUD designer waits) · Moon Miner: yes (HUD, title and game-over menus, gamepad) · docs: [Game UI](../Reference/GameUI.md)

## Reflection and persistence

- [x] **`MSTRUCT` and `MPROPERTY`** on C++26 annotations · engine: yes · editor: yes (Details) · Moon Miner: yes (categories, clamps, enums) · docs: [Reflection](../Reference/Reflection.md), [guide 13](../Guides/13-ReflectingComponents.md)
- [x] **Component registry** · engine: yes · editor: yes (Add component) · Moon Miner: yes · docs: [Reflection](../Reference/Reflection.md#components-and-behaviors-in-tools)
- [x] **Property text** (deterministic TOML, `Redirect`) · engine: yes · editor: yes · Moon Miner: yes · docs: [Reflection](../Reference/Reflection.md#saving-as-text)
- [x] **Scenes, one file per object** · engine: yes · editor: yes · Moon Miner: yes (`Scenes/Moon`) · docs: [Scenes](../Reference/Scenes.md), [guide 15](../Guides/15-MakingAScene.md)
- [x] **Entity ids and references** (`FEntityId`, `FEntityRef`) · engine: yes · editor: yes (entity picker) · Moon Miner: yes · docs: [Scenes](../Reference/Scenes.md#entity-ids-and-references)
- [x] **World Settings** · engine: yes · editor: yes · Moon Miner: yes · docs: [Scenes](../Reference/Scenes.md#world-settings)
- [x] **Prefabs** (nesting, variants, scene instances) · engine: yes · editor: yes (through instances) · Moon Miner: yes (Ship, Flame, Crystal; no scene instance yet) · docs: [Prefabs](../Reference/Prefabs.md), [guide 16](../Guides/16-MakingAPrefab.md)
- [ ] **Schema versions and migrations** · engine: no · docs: [Reflection](../Reference/Reflection.md#what-comes-next)
- [ ] **Typed asset references** (`TAssetRef<T>`, `TAssetHandle<T>`) · engine: no · Moon Miner: no (looks up content by string keys) · docs: [roadmap step 3](EngineGuide.md#14-roadmap), [Backlog](Backlog.md#moon-miner)
- [ ] **`Serialize(FArchive&)` and binary cooked data** · engine: no · docs: [Engine Guide](EngineGuide.md#6-reflection-and-serialization-planned)
- [ ] **Instances and pastes through reflection**, not text · engine: no · docs: [Backlog](Backlog.md#engine-runtime)

## Assets

- [x] **Asset ids and `.meta` files** · engine: yes · editor: yes · Moon Miner: yes · docs: [Assets](../Reference/Assets.md#asset-ids-fassetid)
- [x] **Asset registry** · engine: yes · editor: yes (Content Browser) · Moon Miner: yes · docs: [Assets](../Reference/Assets.md#the-registry-massetregistry)
- [x] **Data files and startup data** · engine: yes · editor: yes · Moon Miner: yes (`GameData.toml`) · docs: [Assets](../Reference/Assets.md#data-files-mdataasset), [guide 4](../Guides/04-AddingContent.md)
- [x] **Importing** (copy a file in, give it a `.meta`) · engine: yes · editor: yes (Import…) · Moon Miner: yes · docs: [Assets](../Reference/Assets.md#importing-fassetimporter)
- [x] **Asset manager** (textures, fonts, sounds, loaded once while held) · engine: yes · editor: yes · Moon Miner: yes · docs: [Assets](../Reference/Assets.md#loading-massetmanager)
- [x] **Asset commands** (rename, move, duplicate, delete with references) · engine: yes · editor: yes · Moon Miner: n/a · docs: [Commands](../Reference/Commands.md#the-asset-commands)
- [ ] **Import settings and reimport** (ImportDialog board) · engine: no · editor: no · docs: [Editor review](UI/EditorReview.md#menus-and-prompts)
- [x] **File watching and hot reload of assets** · engine: yes (`MFileWatcher`, the asset manager) · editor: yes · docs: [Assets](../Reference/Assets.md#files-changed-while-the-program-runs), [Editor](../Reference/Editor.md#files-changed-outside-the-editor)
- [ ] **Reference viewer** (dependency graph) · engine: partial (the data exists) · editor: no · docs: none
- [ ] **An index of references** built from reflection · engine: no (text search) · docs: [Backlog](Backlog.md#authoring-and-editor)
- [ ] **Texture compression and streaming** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#texture-compression-and-streaming)

## Rendering 2D

- [x] **2D renderer on SDL** (rectangles, textures, render targets) · engine: yes · editor: yes (viewport render target) · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#mrenderer)
- [x] **PNG textures** (`SDL_LoadPNG`) · engine: yes · editor: yes (tiles, sprites) · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#mtexture-and-mfont)
- [x] **Text from TrueType fonts** (stb_truetype glyph atlas) · engine: yes · editor: n/a (the editor uses the UI fonts) · Moon Miner: yes (HUD) · docs: [Engine Module](../Reference/EngineModule.md#mtexture-and-mfont)
- [x] **`FCamera2D`** · engine: yes · editor: yes · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#fcamera2d)
- [x] **World renderer** (sprites sorted by draw order, then by entity) · engine: yes · editor: yes · Moon Miner: yes · docs: [World](../Reference/World.md#drawing-sprites-and-cameras)
- [x] **Draw batching** and sprite sorting (draw order, then height or texture) · engine: yes (`FSpriteBatches`, one call per run of a texture) · docs: [World](../Reference/World.md#drawing-sprites-and-cameras)
- [ ] **Sprite sheets and slicing** · engine: no · editor: no (SpriteEditor board) · docs: [The editor, step 6](Decisions/Editor.md#passes)
- [x] **Sprite flipbook animation** · engine: yes · editor: Details only (the FlipbookEditor board waits) · Moon Miner: yes (the ship's flame) · docs: [Flipbooks](../Reference/Flipbooks.md)
- [ ] **Tilemaps** · engine: no · editor: no (TilemapEditor board) · docs: [catalogue](Research/FeatureCatalogue.md#tilemaps)
- [ ] **2D lights and shadows** · engine: no · editor: no (Lit equals Unlit) · docs: [catalogue](Research/FeatureCatalogue.md#2d-lights-and-shadows)
- [ ] **Particles** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#particles-and-vfx)

## Rendering 3D

- [ ] **Renderer on SDL_GPU** (Vulkan, Direct3D 12, Metal) · engine: no · docs: [Engine Guide](EngineGuide.md#renderer), [catalogue](Research/FeatureCatalogue.md#3d-renderer-with-pbr-materials)
- [ ] **Shader pipeline** (Slang compiled offline to SPIR-V, DXIL and Metal) and hot reload · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#shader-pipeline-and-hot-reload)
- [ ] **PBR materials and the material editor** · engine: no · editor: no (MaterialEditor boards) · docs: [catalogue](Research/FeatureCatalogue.md#node-graph-material-editor)
- [ ] **Lights, shadows, post-processing** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#rendering-3d)
- [ ] **glTF import and the static mesh viewer** · engine: no · editor: no · docs: [catalogue](Research/FeatureCatalogue.md#gltf-import)
- [ ] **Culling, LOD, render graph** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#frustum-culling)
- [x] **Perspective editor view** of the 2D world (orbit, pan, zoom) · engine: n/a · editor: yes · Moon Miner: n/a · docs: [Editor](../Reference/Editor.md#the-viewport)

## Physics 2D

- [x] **Bodies, colliders and sensors** (Box2D 3.2) · engine: yes · editor: yes (components in Details, colliders drawn) · Moon Miner: yes (ship, rocks, debris) · docs: [2D Physics](../Reference/Physics2D.md#bodies-and-colliders), [guide 17](../Guides/17-MakingThingsCollide.md)
- [x] **One physics step in the Physics tick group** · engine: yes · editor: yes (in Play) · Moon Miner: yes · docs: [2D Physics](../Reference/Physics2D.md#one-step), [design](Decisions/Physics2D.md)
- [x] **Contacts** · engine: yes · editor: yes (debug drawing) · Moon Miner: yes (hits, bumps) · docs: [2D Physics](../Reference/Physics2D.md#contacts-and-sensors)
- [ ] **Ray and shape queries, joints, collision layers** · engine: no · docs: [2D Physics](../Reference/Physics2D.md#what-comes-next)
- [ ] **Bodies on entities with parents** · engine: no (simulated in the wrong place) · docs: [Backlog](Backlog.md#engine-runtime)

## Physics 3D

- [ ] **3D physics on Box3D** · engine: no · editor: no · Moon Miner: n/a · docs: [Engine Guide](EngineGuide.md#physics), [catalogue](Research/FeatureCatalogue.md#3d-physics)

## Audio

- [x] **Sounds** (`.wav` assets, play once or in a loop, volume, master volume, no-device mode) on SDL3 audio streams · engine: yes · editor: yes (double-click a sound to hear it) · Moon Miner: yes (engine, laser, ore, bank, hits, bumps) · docs: [Audio](../Reference/Audio.md), [guide 18](../Guides/18-PlayingSounds.md)
- [ ] **Loops that stop when the world pauses** · engine: no · Moon Miner: no · docs: [Backlog](Backlog.md#moon-miner)
- [/] **Streamed music and compressed formats**: Ogg Vorbis sounds load (stb_vorbis), decoded whole; streaming waits · engine: partly · Moon Miner: yes (the game-over jingle) · docs: [Audio](../Reference/Audio.md#sounds)
- [x] **Sounds in the world** (pan and fade with distance) · engine: yes · Moon Miner: yes (ore and bumps from their side) · docs: [Audio](../Reference/Audio.md#sounds-in-the-world)
- [/] **Groups and buses** (effects, music) and the sound editor: buses with volume settings are built; the sound editor waits · engine: yes · editor: no (SoundEditor board) · docs: [Audio](../Reference/Audio.md#buses)

## Animation and tweening

- [/] **Tween library** (easing, sequences, timelines): easing, tweens with delays, loops, yoyo, curves and handles are built; sequences and timelines wait · engine: yes · Moon Miner: yes · docs: [World](../Reference/World.md#tweens-mtweens)
- [x] **Curves and the curve editor** · engine: yes · editor: yes · docs: [Core utilities](../Reference/CoreUtilities.md#fcurve); several curves on one graph and curve assets wait
- [x] **Sprite flipbooks** · engine: yes · editor: Details only (FlipbookEditor board waits) · docs: [Flipbooks](../Reference/Flipbooks.md)
- [ ] **Skeletal animation** · engine: no · docs: [catalogue](Research/FeatureCatalogue.md#skeletal-animation)

## Editor

Each tool is a [tool folder](../Reference/CodingStandard.md#module-layout) in the editor program, with a drawing panel, a library and its data.

- [x] **Main window** (menu bar, play controls, Build & Run, status bar) · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#the-window)
- [x] **Viewport** (tools and gizmos, snaps, view modes, Show menu, navigation gizmo, view menu, play banner) · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#the-viewport). The Lighting and Complexity modes have no system behind them yet ([Backlog](Backlog.md#authoring-and-editor))
- [x] **Viewport: pilot a camera, split viewports, view bookmarks** · editor: yes · docs: [Editor](../Reference/Editor.md#panes-and-bookmarks)
- [x] **Outliner** (folders, filters, search, multi-select) · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#the-window)
- [x] **Details** (from reflection, prefab bar, changed marks, many entities) · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#details)
- [x] **Many entities at once** · editor: yes · docs: [Editor](../Reference/Editor.md#many-entities-at-once)
- [x] **Scenes panel and World Settings panel** · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#the-window)
- [x] **Content Browser** · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#the-content-browser)
- [x] **History** · editor: yes · docs: [Editor](../Reference/Editor.md#undo-the-palette-and-history)
- [x] **Commands panel** (recent commands) · editor: yes · docs: [Editor](../Reference/Editor.md#the-window)
- [x] **Problems panel** (missing assets and entities, sprites without a transform) · editor: yes · docs: [Editor](../Reference/Editor.md#the-window)
- [x] **Project Settings and Editor Preferences** (layers, keyboard shortcuts) · editor: yes · docs: [Editor](../Reference/Editor.md#project-settings)
- [x] **Agent Session panel** (approval modes) · editor: yes, but no agent connects until the MCP adapter · docs: [Editor](../Reference/Editor.md#the-window)
- [x] **Command palette** (Ctrl K) · editor: yes · docs: [Editor](../Reference/Editor.md#undo-the-palette-and-history)
- [x] **Scene dialogs** (new, open, save as, save before closing) · editor: yes · docs: [Editor](../Reference/Editor.md#scenes)
- [x] **Right-click menus** · editor: yes · docs: [Editor](../Reference/Editor.md#right-click-menus)
- [x] **Play in the editor** (Play, Pause, Step, Stop) · editor: yes · Moon Miner: yes · docs: [Editor](../Reference/Editor.md#two-worlds), [guide 12](../Guides/12-UsingTheEditor.md)
- [x] **Fast restart** after a code change (Rebuild and Restart Editor), reopening the scene, prefab tabs, selection and views · editor: yes · docs: [Editor](../Reference/Editor.md#restarting-after-a-code-change)
- [x] **Play options** (simulate, play from here, eject and possess, time scale) and **camera piloting** · editor: yes · Moon Miner: yes (Play from Here starts the ship) · docs: [Editor](../Reference/Editor.md#play-options)
- [x] **Prefab editor** in a document tab, with the Instances panel · editor: yes · CLI: yes (`prefab.edit`) · docs: [Editor](../Reference/Editor.md#prefab-tabs), [Prefabs](../Reference/Prefabs.md#editing-a-prefab-on-its-own)
- [ ] **Asset editors**: sprite, flipbook, tilemap, data asset, input actions, sound, material, shader, HUD designer, curve, particle, static mesh viewer · editor: no · docs: [design canvas](UI/README.md), [catalogue](Research/FeatureCatalogue.md)
- [ ] **Several scenes open in tabs** · editor: no · docs: [Editor](../Reference/Editor.md#what-comes-next)
- [ ] **Autosave and crash recovery** · editor: no · docs: [Editor review](UI/EditorReview.md#menus-and-prompts)
- [ ] **Source control status** · editor: partial (the branch shows in the status bar) · docs: none
- [ ] **Plugin manager** · editor: no · docs: [catalogue](Research/FeatureCatalogue.md#plugins-and-extensions)
- [ ] **Test runner panel** · editor: no · docs: [Backlog](Backlog.md#tools), [catalogue](Research/FeatureCatalogue.md#test-runner-and-automation)

## Authoring and CLI

- [x] **Command registry** · engine: yes (Authoring) · editor: yes · Moon Miner: yes (its scene was built with it) · docs: [Commands](../Reference/Commands.md#running-a-command), [guide 14](../Guides/14-CommandsAndUndo.md)
- [x] **Transactions and undo** · engine: yes · editor: yes · docs: [Commands](../Reference/Commands.md#transactions)
- [x] **World, scene, prefab and asset commands** · engine: yes · editor: yes · docs: [Commands](../Reference/Commands.md#the-worlds-commands)
- [x] **Commands in the console and `-Exec`** · engine: yes · editor: yes · docs: [Editor](../Reference/Editor.md#commands)
- [x] **`<Project>CLI`** (one-shot, session, JSON results) · engine: yes · editor: n/a · Moon Miner: yes (`MoonMinerCLI`, step 5 exit test) · docs: [CLI](../Reference/CLI.md)
- [x] **Scene problems** (validation of references) · engine: yes · editor: yes (Problems) · docs: [Editor](../Reference/Editor.md#the-window)
- [ ] **Undo keyed by `FEntityId`** · engine: no (by storage slot) · docs: [Backlog](Backlog.md#authoring-and-editor)
- [ ] **One writer at a time**: CLI commands going through an open editor · unverified · docs: [Engine Guide](EngineGuide.md#11-editor-headless-authoring-and-ai)

## Debug and profiling

- [x] **Insights capture and overlay panel** (frame graph, timeline, timers) · engine: yes · editor: yes · Moon Miner: yes · docs: [Moon Insights](Decisions/Insights.md#what-is-built)
- [/] **Insights viewer**: `.mtrace` files, Chrome trace export and the standalone program are built; channels, sessions, live streaming, GPU zones and memory wait · engine: partly · docs: [Moon Insights](Decisions/Insights.md#what-comes-next), [catalogue](Research/FeatureCatalogue.md#profiling)
- [x] **Stats and Output Log panels** · engine: yes · editor: yes · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#the-developer-overlay)
- [x] **Debug drawing** (categories, `show`, `debug.Show`, physics shapes) · engine: yes · editor: yes (Show menu) · Moon Miner: yes · docs: [Debug Drawing](../Reference/DebugDraw.md)
- [ ] **Debug text in the world, timed shapes** · engine: no · docs: [Debug Drawing](../Reference/DebugDraw.md#what-comes-next)
- [x] **Console** with console variables · engine: yes · editor: yes · Moon Miner: yes · docs: [Engine Module](../Reference/EngineModule.md#the-console)
- [ ] **GPU capture button** (RenderDoc) · engine: no · docs: [Engine Guide](EngineGuide.md#13-dependencies)
- [ ] **Cheat commands that change game state** · engine: no · Moon Miner: no · docs: [Backlog](Backlog.md#gameplay-and-input)

## Shipping, cooking and packaging

- [x] **Shipping configuration** (no editor, no developer tools, `-O2`) · engine: yes · editor: n/a (Shipping has no editor) · Moon Miner: unverified (no record of a Shipping build of it) · docs: [Build System](../Reference/BuildSystem.md#build-configurations)
- [ ] **Screenshot and scripted-click options compiled out of Shipping** · engine: no · docs: [Backlog](Backlog.md#engine-runtime)
- [ ] **Validate, cook, package** · engine: no · editor: no (Ship board) · docs: [Engine Guide](EngineGuide.md#12-building-and-shipping), [catalogue](Research/FeatureCatalogue.md#asset-cooking-and-packaging)
- [ ] **Platform and packaging settings** (icon, game name, version, included scenes) · engine: no · editor: no · docs: none
- [ ] **A clean Shipping run with no source content** checked · unverified · docs: [Engine Guide](EngineGuide.md#12-building-and-shipping)

## Automation, MCP and agents

- [x] **Headless project creation** (`Launcher -NewProject`) · engine: yes · docs: [Projects and the Launcher](../Reference/ProjectsAndLauncher.md#command-line)
- [x] **Unit tests** (doctest, `Build.sh --test`) · engine: yes · Moon Miner: yes (rule tests) · docs: [guide 6](../Guides/06-WritingTests.md)
- [x] **Recorded runs** (`-Play -Seed -Autopilot`, five seeded runs checked bit for bit) · engine: yes · Moon Miner: yes · docs: [World](../Reference/World.md#headless-worlds)
- [x] **CLI sessions with JSON results** for scripts and agents · engine: yes · docs: [CLI](../Reference/CLI.md)
- [ ] **MCP adapter** over the CLI session · engine: no · editor: no · docs: [roadmap step 8](EngineGuide.md#14-roadmap)
- [ ] **Agent approvals that act** (the panel exists) · editor: no · docs: [Editor](../Reference/Editor.md#the-window)
- [ ] **Agent activity in the viewport** · editor: no · docs: none

## Documentation

- [x] **Guides 1 to 18**, in reading order · docs: [index](../README.md#guides)
- [x] **Reference pages** for every built module · docs: [index](../README.md#reference)
- [x] **Planning pages** and the [design canvas](UI/README.md) · [index](README.md)
- [x] **Moon Miner README and one-page design** · docs: [Moon Miner](../../../Projects/MoonMiner/README.md)
- [x] **Engine Guide tables up to date**: sections 2, 4 and 13 list what exists today · docs: [Engine Guide](EngineGuide.md#13-dependencies)
- [ ] **A guide for the command-line tool**: no guide walks through `<Project>CLI` yet; the [reference](../Reference/CLI.md) does · docs: none
