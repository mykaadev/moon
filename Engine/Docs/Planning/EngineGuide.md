# Engine Guide

> A small, modular, native C++ engine built for learning, game development and autonomous authoring.

**Status:** V0.1 in progress. Sections describe the intended design; the roadmap (section 14) shows what exists. For how the existing parts work, see the [reference documentation](../README.md).

## 1. Philosophy and scope

- **Runtime first:** a game runs without the editor, authoring tools or AI integration.
- **Game first:** the engine grows out of real games, not ahead of them. Every feature names the game or tool that needs it.
- **Composition first:** entities are assembled from components, which hold data, and behaviours, scripts that hold the logic.
- **Agent-native:** people, scripts and AI use the same authoring operations, and everything a window can do, a command line can do.
- **Persistent identity:** references survive renaming and moving assets and objects.
- **One vocabulary:** prefixed type names, engine-owned containers and strings, the same module layout everywhere.
- **Simple by default:** concrete implementations, explicit ownership, ordinary C++.
- **Learn by building:** a library is welcome when it removes incidental work, not when it replaces the part of the engine worth understanding.

Targets: Linux and Windows, native C++ gameplay, basic 2D and 3D rendering, physics, a graphical editor and standalone game export. Build only enough to ship a small original game first.

## 2. Architecture

The engine is a self-contained folder; games are separate projects anywhere on disk.

```text
Engine/
  Source/
    Runtime/        Core, Assets, World, Physics2D, UI, Engine, Projects
    Programs/       Game (shared main logic), Launcher, Editor, CLI
  Templates/        new-project templates
  Config/           engine data compiled into programs, such as the layout presets
  CMake/, ThirdParty/, Docs/
Projects/
  Sandbox/          a sample game
```

Dependency direction (arrows point to what is used):

```text
Launcher ─────────► Engine, Projects
Editor ───────────► Authoring ──► Engine ──► Core
CLI ──────────────► Authoring
<Game> ───────────► GameProgram ──► Engine
Gameplay modules ─► Engine
```

- **Core:** engine types, logging, checks, results, files, GUIDs, math, reflection and property text.
- **Engine:** application loop, window, input, rendering, audio, assets, debug UI, platform services.
- **Projects:** project descriptors and templates.
- **Authoring:** editable documents, commands, transactions, importing, validation, cooking.
- **Programs:** the game program, the Launcher, the Editor and a CLI.

### Threads

Gameplay runs on one thread, and its results never depend on how many threads there are. Everything else is built so that work can move off that thread without changing the systems around it:

| Work | Thread | When |
| --- | --- | --- |
| Gameplay, the world's behaviours and subsystems | the main thread | always |
| Audio mixing | SDL's audio thread | built |
| Loading and streaming: reading files, decoding images and sounds | worker threads, as requests that hand back results | textures built; sounds with streamed music |
| Physics' inner work | worker threads, through Box2D's (and later Box3D's) task callbacks | built |
| Rendering | the main thread, from a per-frame snapshot; a render thread with the 3D renderer (step 7) | snapshot built; thread in step 7 |

The job system (`MJobSystem`, [Core utilities](../Reference/CoreUtilities.md#jobs-mjobsystem)) is Moon's own and small: worker threads, a parallel-for over ranges, counters to wait on, and the waiting thread helps with the work (enkiTS is the model). The rules that make this possible apply to all code from now on:

- **One owner per frame.** Every piece of data has one owner that writes it; others read it through the owner, never mid-frame from another system.
- **Rendering reads a snapshot.** Each frame the game builds what to draw as plain data (`FRenderFrame`: the camera, the sorted sprites, the debug shapes), and rendering reads only that, never the live world. A render thread later takes the same snapshot.
- **Loading is request, then result.** A load starts with a request and finishes with a result handed back on the main thread; nothing waits on a file in the middle of a frame.
- **No mutable globals**, so a worker never meets hidden shared state.

### Project executables

Everything links statically and no code is loaded at run time. The Editor and CLI therefore need to be built *with* a project's gameplay code to know its components. Each project builds its own executables, assembled from an engine program plus the project's modules:

| Executable | Contains | Exists |
| --- | --- | --- |
| `<Project>` | GameProgram + gameplay modules | yes |
| `<Project>Editor` | EditorProgram + gameplay modules | yes: the [editor](../Reference/Editor.md), in Debug and Development |
| `<Project>CLI` | CLIProgram + gameplay modules | yes: the [CLI](../Reference/CLI.md) |

A project build includes the engine as a subfolder and compiles only the engine targets it uses. The [Architecture reference](../Reference/Architecture.md) explains the details.

### Build system

Each module's build file is one declarative call; all raw CMake lives in `Engine/CMake`. A custom build tool would be a second build system to maintain that IDEs do not understand, so CMake stays underneath. See the [Build System reference](../Reference/BuildSystem.md).

Configurations: Debug (sanitizers), Development, Shipping. Shipping links no editor or authoring code.

## 3. Language and conventions

C++26 with GCC 16.2 or newer, CMake and Ninja. C++26 is required for static reflection (section 6).

| Platform | Compiler | Notes |
| --- | --- | --- |
| Linux | GCC 16.2+ with `-freflection` | primary development platform |
| Windows | GCC 16.2+ from MinGW-w64 (MSYS2) | until other compilers ship reflection |

As of November 2026, mainline Clang and MSVC have no reflection support. Clang-based tools (clangd, clang-format) still work: reflection syntax stays inside Core.

Naming, ownership, errors, comments and file layout are in the [Coding Standard](../Reference/CodingStandard.md).

## 4. The engine layer over C++

The engine provides a vocabulary for making games while staying recognizable C++.

**Engine types over the standard library.** Public engine headers use engine types (`TArray`, `FString`, `TMap`, `TOptional`, `TUniquePtr`, `TResult`, ...) so game code never needs `std::`. Each wraps the matching standard type: no custom allocators, no reimplemented algorithms, but one naming style, `int32` sizes, and checked access in development builds. See [Core Types](../Reference/CoreTypes.md).

| Engine API | Why it exists | Status |
| --- | --- | --- |
| Containers, strings, optional, smart pointers, functions | one vocabulary, checked access | done |
| `TResult`, `FError`, `ENGINE_CHECK` | errors for situations, checks for bugs | done |
| `FGuid` | stable identity, independent of memory addresses and paths | done |
| `FVector2`, `FVector`, `FColor`, `FMath` | consistent math and conventions | done, with `FQuat`, `FRotator` and `FTransform` |
| `FLog` | consistent diagnostics | done |
| `FPath`, `FFileSystem` | UTF-8 paths, error-returning file access | done |
| `MEntity`, `FEntityRef`, `FEntityId` | validated world-local and persistent entity access | done ([Scenes](../Reference/Scenes.md#entity-ids-and-references)) |
| `TAssetRef<T>`, `TAssetHandle<T>`, `FAssetId` | typed asset identity and managed access | later |
| `MWorld` | entity lifetime, queries, simulation | done |
| `MInput`, `MInputActions` | keys, and named actions with contexts and bindings | done |

**Abstraction rule:** add a boundary when it hides a real implementation detail or establishes an engine invariant. Do not create an interface, factory and manager for every class. Third-party types stay out of public engine headers.

## 5. World and gameplay (planned)

EnTT, used privately inside `MWorld`. Entities have no inheritance hierarchy.

- An authored entity has an immutable `FEntityId`; a runtime entity has a generation-checked handle tied to its world.
- Components are plain data; behaviours are scripts stacked on an entity, and subsystems are managers.
- A component that points at another entity uses `FEntityRef`, never a raw handle.
- Transforms support parent-child hierarchies, reject cycles, and define local and world transforms explicitly.
- Structural changes during iteration are queued and applied afterwards.
- The world owns entity and component lifetimes; no raw ECS handle is ever saved.
- Editor and play worlds are separate; stopping play discards simulation changes.

Gameplay is behaviours, scripts on one entity that stack and work together, in C++ always and later in a script language too. A subsystem is a separate manager there is one of, in a scene or across the session:

```cpp
class MPlayerMovement final : public MBehaviour
{
public:
    void OnSetup() override;
    void OnStart() override;
    void OnUpdate(float DeltaTime) override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDestroy() override;

    float Speed = 600.0f;     // next: saved in scenes and prefabs, edited in Details
};

Player.AddBehaviour<MPlayerMovement>();

class MScoreKeeper final : public MSubsystem { ... };
```

Everything else that happens to an entity, such as a body's overlaps, is an event on the component it happens to, which a behaviour binds to in `OnStart`; the binding goes with the behaviour.

The frame loop (already implemented for application clients) is:

1. Poll platform events and update input.
2. Run zero or more fixed steps (gameplay fixed update, physics, transforms).
3. Run the variable update.
4. Apply queued changes, update transforms, extract the render scene, render with positions interpolated between the last two fixed steps.
5. Present and collect diagnostics.

Prefabs are reusable entity hierarchies, not C++ subclasses. Instantiation generates new entity GUIDs and remaps internal references (every `FEntityRef` found through reflection), storing the source prefab GUID and explicit overrides. Nested prefabs come later.

## 6. Reflection and serialization (planned)

C++ holds the authoritative property schema. Types and properties are marked with annotations that C++26 static reflection reads at compile time: no code generator, no generated files, no mandatory base class.

```cpp
struct MSTRUCT("Health") FHealthComponent
{
    MPROPERTY(EditAnywhere, Category("Health"), ClampMin(0))
    float Health = 100.0f;

    MPROPERTY(EditAnywhere, Category("Health"), ClampMin(1), Redirect("MaxHP"))
    float MaxHealth = 100.0f;

    MPROPERTY(VisibleAnywhere, Transient)   // shown in the editor, never saved
    float TimeSinceLastHit = 0.0f;

    MPROPERTY(SaveGame)                     // written only to save games
    int32 TimesDied = 0;

    float CachedRatio = 0.0f;               // no marker: invisible to the engine
};
```

Each module registers its types explicitly, one line per type; reflection fills in the properties.

| Specifier | Meaning |
| --- | --- |
| *(none)* | saved, not shown in the editor |
| `EditAnywhere` / `VisibleAnywhere` | editable / read-only in the inspector |
| `Transient` | never saved |
| `SaveGame` | saved only to save games |
| `Category`, `DisplayName`, `Tooltip` | inspector presentation |
| `ClampMin`, `ClampMax` | validation, enforced by the inspector and authoring commands |
| `Redirect("OldName")` | old files using the previous name still load |

Mechanics, verified by a prototype with GCC 16.2:

- `MPROPERTY(...)` expands to one C++26 annotation holding a compile-time property description. Specifier names live in a dedicated scope brought in by the macro, so they never collide with gameplay names.
- Without reflection support (clangd in an IDE), the markers expand to nothing, so gameplay headers still parse.
- String specifiers are stored with `std::define_static_string`, hidden inside Core.
- If a required compiler lacks reflection, a small header tool could read the same markers.

Serialization:

- Only values that differ from the type's defaults are saved, keeping files small and diffs meaningful.
- A type may define `void Serialize(FArchive& Ar)` (one format-independent function for loading and saving) and `void PostLoad()`.
- Each type has a schema version; documents record the version of every component they contain, and migrations run when it changes.
- One text format, TOML: parsed with toml++, written by an engine emitter in registration order with shortest round-trip floats, so output is deterministic. Binary cooked data serializes fields explicitly.

## 7. Assets and persistent references (planned)

**Paths are for people. GUIDs are for the engine.**

- Every asset has an immutable GUID, in its header or (for files such as PNG and glTF) in a companion `.meta` file.
- `TAssetRef<T>`: typed, serializable, non-owning reference; `TAssetHandle<T>`: managed access to a loaded asset, never serialized.
- `MAssetRegistry` maps GUID → path, type, version, dependencies. It is a rebuildable index, not the source of identity.
- Move/rename/reimport keep the GUID; duplicate assigns a new one; delete reports broken references.
- Until cooking exists, the runtime loads a few source formats directly (PNG, TOML). Once it exists, Shipping loads only cooked data.

## 8. One file per object

Each independently authored object (an entity with its components) is its own file, named by GUID, inside the scene's `Objects/` folder. Bulk data such as tilemaps is one asset, not thousands of files. Built: [Scenes](../Reference/Scenes.md).

```toml
[Object]
Id = "ea3b9f24-4ea5-42b4-83fe-a34c820cba11"
Name = "Player"
Format = 1

[Components.Transform]
Local.Location = [0.0, 0.0, 100.0]

[Components.Health]
Health = 80.0
```

Only modified objects are saved, each with an atomic file replacement. Rotations are written as quaternions for now, `[X, Y, Z, W]`; per-component schema versions come with the first change of a component's layout.

## 9. Configuration and plugins

The project file describes the game ([format](../Reference/ProjectsAndLauncher.md)). Its CMake file selects engine modules; there is no second list in the project file.

Settings are typed and layered: code defaults → project → platform → local user → command line → console. Shipping never reads the user's development settings, and keeps cheats at their defaults. Built: [Settings](../Reference/Settings.md) (`MSettings` in Core, owned by the application). Settings are switches and preferences, not gameplay tuning, which stays authored data.

A plugin (later) is a package of optional modules with a TOML descriptor, registered explicitly. No dynamic loading or hot reload in V0.1.

## 10. Rendering and physics

### Coordinate conventions

- Left-handed: +X forward, +Y right, +Z up. One unit is one centimeter.
- Runtime rotations are quaternions. Authored rotations are `FRotator` values in degrees: Roll about X, Pitch about Y, Yaw about Z, applied roll, then pitch, then yaw. Documents store the authored values, written with named fields.
- A 2D scene is a 3D scene seen through an orthographic camera. There is no separate 2D mode, and the editor is the same for 2D and 3D. Two 2D setups are first-class; each scene has one, and new scenes take the project's default 2D plane:
  - **Top-down:** the XY plane, seen from the Top view (looking down −Z). Z is height and draw order. A 2D position (x to the screen's right, y to its top) is the world point X = y, Y = x. A 2D angle θ, counterclockwise from the screen's right, is the yaw 90° − θ.
  - **Side view:** the YZ plane, seen from the Front view (looking along +X). X is depth and draw order. A 2D position (x, y) is the world point Y = x, Z = y.
- Sprites and tilemaps carry their plane. Box2D maps to the scene's plane and to meters at the integration boundary.
- New projects default to the top-down plane (XY); a project setting changes the default, and each scene can choose.
- Today's 2D code (step 1) uses `FVector2` world positions: X right, Y up, centimeters, angles counterclockwise from +X. Moon Miner is top-down, so step 2 maps it onto the 3D convention with the top-down rule above when `MWorld` arrives.

### Renderer

The renderer consumes data extracted from the world; it never edits entities. Backend types stay private.

Now: SDL's 2D renderer with rectangles, PNG textures, world-space sprites through `FCamera2D`, text from a TrueType glyph atlas, ImGui, sprites sorted by draw order and drawn in one call per run of a texture ([World](../Reference/World.md#drawing-sprites-and-cameras)). The SDL path and `FCamera2D` are stand-ins: the step 7 renderer has one camera with a view and a projection (perspective or orthographic), and draws 2D scenes as flat quads with it, sorted by view depth and then by sorting layer. For 3D, the renderer is our own, on SDL_GPU (decided 2026-12-01): SDL_GPU is the thin layer over Vulkan, Direct3D 12 and Metal, as an RHI is, and the renderer above it owns the frame: physically based materials, lights and shadows, post-processing. Shaders are written once in Slang and compiled offline to SPIR-V, DXIL and Metal.

### Physics

Box2D for 2D and Box3D for 3D (decided 2026-12-01): one author, one style of API, the same ideas in both. Physics owns its bodies; components hold settings, not backend pointers. Dynamic bodies are root entities at first, so physics writes world transforms directly. Built for 2D: the [2D Physics](../Reference/Physics2D.md) reference and its [design](Decisions/Physics2D.md).

## 11. Editor, headless authoring and AI

The editor is a client of Authoring, not the authoring implementation.

```text
Editor UI / CLI / MCP adapter
             │
     Authoring commands: schema · validate · execute · undo
             │
    Project, assets, editable world
```

- Every mutation is a command with typed inputs, a machine-readable schema and structured results. Commands validate first, record undo state (reflected property snapshots), and group into transactions.
- The CLI has a one-shot mode and a session mode (JSON-RPC over standard input/output or a socket) for play, step, input and queries. The MCP adapter is a thin layer over the session mode.
- One writer at a time: with an editor open, CLI commands go through it.
- Agents must be able to discover commands and component schemas, edit scenes and assets, build, play, send input, query state, capture screenshots and logs, and package a game.

Already in place: headless project creation (`Launcher -NewProject`), `-ExitAfterFrames` and `-Screenshot` on every application, smoke tests with an invisible window.

## 12. Building and shipping

Workflow: build (`Build.sh`) → validate → cook → package → run.

- Validate component schemas, plugin dependencies, the startup scene and referenced assets.
- Cook authored text and source assets, including shaders, into versioned runtime data with a simple GUID → payload manifest.
- Package the game executable (already statically linked) with its cooked data.
- Verify that a clean Shipping build runs with no editor, authoring code, source content or development settings.

## 13. Dependencies

| Area | Library | Status |
| --- | --- | --- |
| Window, input, 2D rendering, processes, dialogs | SDL3 3.4 | in use |
| Debug and tool UI | Dear ImGui 1.93, docking branch, behind the UI layer | in use |
| UI fonts and icons | Inter 4.1, JetBrains Mono 2.304, Lucide 1.84: subsets compiled into the UI module | in use |
| TOML | toml++ 3.5 | in use |
| Tests | doctest 2.5 | in use |
| Image loading | SDL3 (`SDL_LoadPNG`) | in use |
| Text | stb_truetype | in use |
| ECS | EnTT 4.0, inside the World module | in use |
| 2D physics | Box2D | in use: the [Physics2D](../Reference/Physics2D.md) module |
| Audio | SDL3 audio streams, with Moon's own mixer | in use |
| 3D rendering | our renderer on SDL_GPU; every shader in Slang, compiled offline | with 3D |
| 3D physics | Box3D | with 3D |
| Model import | fastgltf | with 3D |
| Profiling | [Moon Insights](Decisions/Insights.md): our own capture API and viewer on the UI layer | capture and overlay panel in use; viewer in step 2 |
| GPU debugging | RenderDoc | as needed |

All pinned by version and hash. A library that ships as a single header or a few files is fetched as those files only, not as its repository; whole archives are for libraries that need their own build (SDL3, Box2D). Every license must be on the allowed list in [Licenses](../Reference/Licenses.md), with its text shipped. No dependency arrives before the work that needs it.

## 14. Roadmap

Game first: write a small game, extract the engine from it, then grow that game until it uses every part of the engine.

**The foundation is complete:** steps 0 to 3 and 5, with the editor shell of 2.5: the standalone engine and its projects, the world with behaviours and subsystems, reflection, scenes, nested prefabs, commands with undo, and the command-line tool. The UI layer (1.5) waits only on its exit test, a long working session with the layouts. The steps after it grow the example (4), then the editor (6) and 3D (7).

- [x] **0. Toolchain and window:** build helpers, presets, build script, sanitizers, doctest, SDL3 window, input, logging, math.
- [x] **0.5 Engine foundations:** engine-owned core types; standalone engine with separate game projects; project descriptors and templates; the Launcher (create, open, build, run) with a headless mode; ImGui in every application; fixed-step loop with interpolation; processes, file dialogs, screenshots.
- [x] **1. First game:** a one-page design for a small original 2D game, then sprites, text, an orthographic camera, game states and simple collision. Exit test: playable from start to game over.
  *Done:* Moon Miner (`Projects/MoonMiner`), play-tested, with rule tests and an autopilot run. Sprites load with SDL's PNG loader and text uses stb_truetype, so no extra libraries came in. A minimal asset slice moved forward from step 3: asset ids, `.meta` files, the asset registry, data files and the project's startup data.
- [ ] **1.5 UI layer:** the [UI Framework](Decisions/UIFramework.md): one style and one widget library on Dear ImGui for every tool, debug panel and plugin, following the approved [design canvas](UI/README.md). Exit test: the Launcher and the debug panels use only the layer; dockable panels with saved layouts work.
  *Status:* in progress. Built: the UI module with the design's tokens, embedded fonts and icons, the core widgets, Launcher v2; the panel registry with docking; layouts saved per user, with presets, named layouts and the tab menu; the developer overlay (F1) with Stats, Output Log and Insights in every game. The Launcher and the overlay draw only with the layer. Left for the exit test: the layouts checked by hand over a long working session.
- [x] **2. Extract the engine:** move reusable game code into modules; `MWorld` with EnTT inside, hierarchy, behaviours (later `MBehaviour` and `MSubsystem`); action input (contexts, bindings); the in-game console with console variables and layered settings. Exit test: the game plays the same, and a headless simulation runs in tests.
  *Done:* [World](../Reference/World.md) (Moon Miner runs on it, and a recorded test proves it plays bit for bit the same, headless), [Input](../Reference/Input.md), [Settings](../Reference/Settings.md) and [the console](../Reference/EngineModule.md#the-console). The test runner panel and the standalone Insights viewer moved to the [backlog](Backlog.md), so the foundations and the editor come first.
- [x] **2.5 Editor shell** (the foundations come first; their order is UI review, editor shell, reflection, commands and undo, scenes): `<Project>Editor` opened from the Launcher; the canvas's Main layout with the viewport, Outliner, Details and Content Browser; an edit world, and Play running the game in its own world inside the viewport, with Pause and Step. Exit test: play Moon Miner in its editor, pause, step, inspect and stop.
  *Foundations:* done, all five: the [UI review](UI/Review.md), the [editor shell](Decisions/EditorShell.md), [reflection](../Reference/Reflection.md), [commands and undo](Decisions/CommandsAndUndo.md) and [scenes](Decisions/Scenes.md).
  *Done:* [Editor](../Reference/Editor.md), [guide 12](../Guides/12-UsingTheEditor.md), the [editor shell design](Decisions/EditorShell.md). Every built screen was first checked against its board ([UI review](UI/Review.md)).
- [x] **3. Reflection and persistence:** `MSTRUCT`/`MPROPERTY`, TOML reading and the deterministic emitter, `FEntityRef`, typed asset references on top of the step 1 registry, one-file-per-object scenes. Exit test: scenes load from TOML; save then reload is byte-identical.
  *Status:* done with the foundations. Built: [reflection](../Reference/Reflection.md) with `MPROPERTY` and `MSTRUCT` on C++26 annotations, the component registry, the editor's Details drawn from reflection ([guide 13](../Guides/13-ReflectingComponents.md)), [property text](../Reference/Reflection.md#saving-as-text), and [scenes](../Reference/Scenes.md) with one file per object, `FEntityId` and `FEntityRef`, and the startup scene ([guide 15](../Guides/15-MakingAScene.md), [design](Decisions/Scenes.md)). The exit test is in the World module's tests. Typed asset references (`TAssetRef<T>`) wait for the first asset type that needs them.
- [ ] **4. Grow the example:** there is no second game; Moon Miner grows to use every engine feature, so it shows how each one is meant to be used: scenes made in the editor, prefabs, Box2D collision, audio, a HUD. Once the [tween library](Research/FeatureCatalogue.md#tween-library) exists, Moon Miner's UI and juice (the small motions that make it feel alive) use it. Exit test: every engine feature has a use in Moon Miner, and every engine change it needed is general-purpose.
  *Status:* started. Moon Miner starts in `Scenes/Moon`, made in the editor, with an entity reference, an Outliner folder, enums, categories and World Settings. Its crystals are prefabs, and its ship's look is the `Ship` prefab, which nests the `Flame` prefab, so its sprite size and draw order are data, not code. Its best score is a session subsystem; its ship, rocks and debris move on the [2D physics](Decisions/Physics2D.md#moon-miner-on-the-physics); it plays [sounds](../Reference/Audio.md) for its engine, laser, ore, banking, hits and bumps. Scene instances have no use in Moon Miner yet: its one scene has no part to share with another.
- [x] **5. Authoring and CLI:** command registry, transactions and undo, `<Project>CLI` one-shot and session modes, prefabs, asset operations. Exit test: build a scene through commands alone.
  *Status:* started with the foundations. Built: the [command registry](../Reference/Commands.md), transactions and undo for the edit world, the world's and the [scene](../Reference/Scenes.md#commands)'s commands, the command palette and History in the editor, and every command in the console and `-Exec` ([guide 14](../Guides/14-CommandsAndUndo.md), [design](Decisions/CommandsAndUndo.md)). [Prefabs](../Reference/Prefabs.md): an instance saves as one object with only its differences and overrides by path. Prefabs nest, variants start from an instance, and a scene places into another as an instance. The commands make, place, apply, revert and unpack them. The [asset commands](../Reference/Commands.md#the-asset-commands). The [command-line tool](../Reference/CLI.md) `<Project>CLI`, one command after another or a session, with JSON results.
  *Done:* the exit test ran: `MoonMinerCLI` made a scene with a sprite, a prefab instance and a folder, saved it, and changed it again in a JSON session.
- [ ] **6. Editor:** one editor for 2D and 3D (a 2D scene is a 3D scene seen through an orthographic camera), viewport with the navigation gizmo, hierarchy, reflection-driven inspector, content browser, gizmos, play in editor, asset editors as document tabs (sprite, flipbook, tilemap, prefab), and the [curve editor](Research/FeatureCatalogue.md#curve-editor) that tweens, animation, particles and materials share. Exit test: editor and CLI edit the same documents through the same commands.
- [ ] **7. 3D:** renderer choice, shader pipeline, glTF, materials, lighting, 3D physics. Exit test: a 3D sample runs alongside the 2D games.
- [ ] **8. Ship and automate:** cook, package, runtime inspection, MCP adapter. Exit test: from a one-page design, an agent authors, builds, tests and exports a small original game with no manual steps.

The [Stack status](StackStatus.md) checks every piece of the stack against what is built, used and documented; the [Feature Catalogue](Research/FeatureCatalogue.md) lists the larger features and libraries that may come after. The [Tech Stack Evaluation](Research/TechStackEvaluation.md) decides, area by area, what Moon keeps, uses, writes itself or leaves for later.

Every step updates the documentation in the same change. It adds a test only where the test protects something real (a hidden invariant, a fixed bug that can come back, or a public contract), as the Tests section of the [Coding Standard](../Reference/CodingStandard.md#tests) describes.

## 15. Not for V0.1

Networking, visual scripting, garbage collection, world partition, custom physics solvers, a custom ECS, custom allocators, a custom build system, a header tool (unless a required compiler lacks reflection), live C++ hot reload, plugin marketplaces, advanced global illumination. (A small job system is planned; see [Threads](#threads).)

The goal is not a miniature AAA engine. It is to understand and build a coherent engine layer over C++ that makes creating games easier. A feature earns its complexity only when a real game or tool needs it.

## 16. Open decisions

- **Windows toolchain:** confirm MSYS2's MinGW-w64 GCC is 16.2 or newer; test `Build.bat`.
- **Save games:** format and location.
- **Engine name:** the engine is called "Engine" in code, paths and settings (`~/.local/share/Engine`); a real name may replace it.
