# Decisions

| Date | Decision | Why |
| --- | --- | --- |
| 2026-12-05 | A physics step readies its new Mesh colliders' collision first: it reads their meshes side by side, makes each mesh's pieces, hull or triangles on a worker of its own, and waits once; a mesh's triangles or hull are made only once a body asks for them | no body falls through ground whose collision is not made yet, with no waiting state per body; the cost is one wait the size of the biggest mesh |
| 2026-12-05 | The physics' debug drawing reads the collision the physics made (its hulls, triangles and pieces), not the mesh data, and counts touches per pair of entities by their pairs of shapes | it draws exactly what collides, in the editor's world too, with no second hull built for drawing; a body of several shapes begins and ends touching once. An asset viewer shows collision through a physics world of its own |
| 2026-12-05 | A collider has one shape. The `Mesh` shape becomes the collision pieces the art gives (`COL_` nodes), each placed by its node, else the mesh's own triangles on a static body and one hull around them on any other; it follows the entity's scale, takes the Static Mesh when it names no mesh, and has no `Offset` | collision edited in the modeling tool sits exactly on the art; static scenery needs no hull build, and hollow shapes stay hollow; hand-made compounds stay child entities |
| 2026-12-05 | The 3D physics makes collision from mesh data itself, kept per asset and made again, with the shapes of the bodies that use it, when the loader has a new copy; the Assets module knows nothing of physics, and collision pieces stay tied to their node | only meshes that a collider names are built; a reload reaches every body |
| 2026-12-05 | The 3D physics changes bodies in place: each setting with its own setter, new shapes on the same body, switched off bodies disabled; a kinematic body moved by its transform sweeps to it over the step unless the move is a teleport, and is written back only when it moves by its own velocities | bodies keep sleeping, touching, joints and ids; moving platforms carry riders; a kinematic child stays on its parent |
| 2026-12-05 | The transform remembers that its last world computation was a teleport (`bTeleported`), for the entity and the entities under it | the world clears `bTeleport` before the physics reads it; children of a teleported entity no longer blend across the jump |
| 2026-12-05 | The world brings world transforms up to date before the `Physics` group as well as after `PostPhysics`; the 3D physics reads world transforms and takes one change list, with nothing drained after its own write-back | the physics sees where gameplay put things in the same step, with no walk up the parents; what it wrote comes back on its list and the compare with its copy skips it |
| 2026-12-05 | The editor view's smooth moves and flight step by the measured frame time, and by the fixed step in runs with -ExitAfterFrames | moves feel the same at any frame rate, and automated screenshots do not depend on the machine's speed |
| 2026-12-04 | The editor's view camera keeps a pose, a field of view and an optional goal of a smooth move, inside its limits; code reads the pose and asks for named moves | its limits cannot be bypassed, and a smooth move ends exactly where an instant one does |
| 2026-12-04 | Command shortcuts are held by a call each frame that lapses by itself, not by reasons that must be removed | a pane or a window that stops drawing stops holding, so a hold can never stay stuck |
| 2026-12-04 | Clicking, orbiting, placing and snapping in the editor find surfaces through one tracing function | one place to change when mesh data and its tree move below the renderer |
| 2026-12-04 | Every change the editor's view makes to the world goes through one writer: one undo step of property.set lines and one transform update | the gizmo, Snap to Floor, piloting and Camera from View write History the same way |
| 2026-12-04 | A camera written from the editor's view gets the yaw-and-pitch rotation that the view reads back when it looks through it, with no roll | piloting a camera and making one from the view give back the same view |
| 2026-12-05 | The sun's farthest cascade is kept from frame to frame: snapped around the camera in steps of 1/16 of its width, split into 8 by 8 regions, and only the rectangle around regions whose casters changed is drawn again; the sun is rounded to a tenth of a degree for every cascade while it is kept, and a sun that steps more than once a second is not kept | the far cascade is the costliest to draw and changes least; redrawing by region keeps shadows exact where a fixed redraw interval left them stale for frames. Measured on Outpost: the far cascade costs about 0.6 of the three near ones together, against 1.4 drawn every frame |
| 2026-12-05 | A caster's shadow hash is its mesh's serial, its exact world placement and its section, independent of the camera | a still mesh keeps its hash as the camera moves, so only real changes redraw a region |
| 2026-12-05 | Cloud shadows will be a separate low-resolution map read with the sun's shadows, not drawn into the cascades | clouds move every frame and would defeat the kept far cascade |
| 2026-12-05 | GPU barriers come from each image's and buffer's tracked last use, written by the pass that uses it; a render graph that orders passes and shares memory waits for Phase 6 (R.35) | exact barriers today with little code; a graph pays off once fog cells and clouds add many passes |
| 2026-12-05 | Every view shares one shadow atlas and the scratch images of its size; each perspective view keeps only its far cascade's map | memory grows with the number of panes only by what each must keep |
| 2026-12-05 | Meshes live in shared pages placed with a virtual allocator; each page draws with one multi-draw per view and cascade, and shadows read a stream of positions alone | one draw per page instead of per mesh kind, and shadow passes read 12 bytes a vertex instead of the whole vertex |
| 2026-12-05 | Tool lines, points and billboards draw after tonemapping, tested against the scene's depth in a shader, with an on-top option | marks keep exact display colors and need no second depth buffer |
| 2026-12-05 | Exposure and shadow settings are structs, `FExposureSettings` and `FShadowSettings`, held by the camera and light components and by the scene view alike | one assignment instead of field-by-field copies that drift apart |
| 2026-12-05 | The passes stay in the renderer; no pass registry for now | a registry is part of the render graph, which waits for Phase 6 |
| 2026-12-05 | Shadow casters stay culled against each cascade's box with its side toward the sun left open; culling against the cascade's slice of the view swept toward the sun moves to R.37 | the open box keeps every caster that can throw a shadow, at no extra cost; the tighter cull needs per-cascade draw lists to pay off |
| 2026-12-05 | The Engine module's tests see its private headers | the renderer's barrier planner and mesh pages are tested where they live, without a public API made only for tests |
| 2026-12-04 | Development and Debug builds link with mold, else lld, Shipping with the default linker; static libraries are thin | a game relinks in under a second instead of about five, and changing an engine file no longer copies a 140 MB library; Shipping keeps the reference linker |
| 2026-12-04 | The engine and games stay static libraries linked into each program; no shared game library for faster links | a game shared library against a static host works on Linux, but Windows needs exports from the host, so the two platforms would build differently; with lld a relink is already under a second |
| 2026-12-04 | Game code gets the 3D view as an argument of `OnDrawUI`: one view per picture, in the painter's points, blended between steps like the picture | the picture, the HUD and the debug texts use one formula, so a marker never lags or drifts from what is drawn, and the renderer keeps no "last view" state |
| 2026-12-04 | A widget follows a screen point that the game binds, in the painter's points, not a world point | the layout knows nothing of cameras; the game decides what is in front of the camera and what shows |
| 2026-12-04 | The free camera is an engine behavior whose four actions have fixed names that the game's `.input` file declares | the game keeps all its controls in one file, where players can rebind them; the engine adds no bindings of its own |
| 2026-12-05 | Components are read with `Get`, `Find` and `Each`, which give them `const`, and changed with `Edit` or `FindToEdit`; the world keeps change lists that each system asks for, and recomputes only the world transforms that changed, checked against a full pass in Debug. Moving the origin marks nothing | physics and rendering stop comparing copies of every entity each step |
| 2026-12-05 | Component changes and change lists are main-thread only, checked in Debug builds | gameplay is single-threaded; workers get snapshots |
| 2026-12-05 | Lists are saved whole: a list of structs as an array of tables, each element with only what differs from its defaults | the files stay readable and diff well, with no per-element ids |
| 2026-12-05 | Each module registers its components with `RegisterComponents` and its subsystem and debug categories with `RegisterSubsystem`, which takes the services it needs; a game's types are registered before the application's first world; a world makes the registered subsystems its entities use, in registration order | a 2D scene pays nothing for 3D physics, and the run order does not depend on load order |
| 2026-12-05 | A registered subsystem is only made by the world, with its first component, and started before the next tick group; `AddSubsystem` refuses registered types | one way to make each subsystem, and a body spawned mid-step is simulated in that same step |
| 2026-12-05 | Entities that a subsystem or tool generates carry `FGeneratedComponent`: tools never save, select, undo or copy them, and the editor's physics ignores them | procedural content shows in the editor without leaking into scene files |
| 2026-12-05 | The project names one game-settings data file: one table named by the settings struct; layout data such as the autopilot route lives in the scene | typed settings edited in Project Settings, and layout edited where it is seen |
| 2026-12-04 | Asset files are read in the Assets module, below the renderer; the asset loader keeps each mesh's CPU data once and shares it with drawing, physics and tools, freeing it when nothing holds it | one reader and one copy; physics and tools need no renderer and no reader of their own |
| 2026-12-04 | Holders of asset data keep the shared pointer they made something from and make it again when the loader's pointer differs | a changed file reaches hulls and picking without callbacks or counters, and held data is never freed under its holder |
| 2026-12-05 | A drawn model's images are decoded by the loader in the same read as its data and handed over once; only data read earlier without them gets a read of the images alone | one job and one error path per model, and no gap in which a scene change frees the data before its images arrive |
| 2026-12-04 | glTF node names give nodes a role: `COL_Box_`, `COL_Sphere_`, `COL_Capsule_`, `COL_Hull_` for collision, `_LOD1` to `_LOD7` for levels of detail, a node with no mesh and no children for a socket; names match without regard to case, and nodes under a node keep its role | the conventions modeling tools and other pipelines already use; no import settings to keep; an empty node with children only groups them, so it is not a socket |
| 2026-12-04 | Tangents are the file's own or made with MikkTSpace | baked normal maps are made against MikkTSpace tangents |
| 2026-12-04 | Smaller texture sizes are made on the CPU, by averaging in linear light; color images use sRGB formats; anisotropic filtering is required | correct brightness at a distance, without a GPU pass to keep |
| 2026-12-03 | The 3D renderer is our own on Vulkan 1.3+ (volk, VMA), replacing SDL_GPU; SDL3 keeps windows, input and sound | exact GPU timings per pass, bindless, async compute, mesh shaders and ray tracing, which SDL_GPU leaves out |
| 2026-12-03 | Light in physical units: lux, nits, camera exposure in EV100, auto exposure; SDR output for now | day, night and indoors look right together, and values can be checked against the real world |
| 2026-12-03 | Clouds are volumes you can fly through and above | the space sample climbs from the ground through the clouds into orbit |
| 2026-12-03 | The 3D sample is a ship in a small star system at real scale: positions in double precision, drawing relative to the camera | it tests the sky, the clouds, the light and the performance at every scale in one flight |
| 2026-12-03 | Skies, light and weather are a module of their own, Atmosphere, with a showcase world, built after the 3D renderer and before the 3D sample | one place for everything a sky needs, which every 3D game can take or leave |
| 2026-12-03 | 3D comes before the editor tools: the renderer and Box3D physics, then Atmosphere, then a 3D sample | the samples are the benchmark; 3D is where the engine must prove it handles thousands of things |
| 2026-12-03 | Every sample has a benchmark mode: thousands of entities, scripted, measured, runnable without a window | the samples test and measure the engine, which is why the world is an entity-component system |
| 2026-12-03 | Insights' live link goes through files in the traces folder for now | it works with no network code; a socket stream can replace it |
| 2026-12-03 | Save games are TOML files in slots under the user's data folder; automated runs keep them in memory | one reflected struct per slot; tests never touch the disk |
| 2026-12-03 | One camera type, `FCameraView`, orthographic or perspective, for every view | 2D is a 3D scene seen through an orthographic camera |
| 2026-12-03 | Every plane conversion goes through the scene's plane (`FScenePlane`): top-down or side | one rule for drawing, physics, sound and picking |
| 2026-12-03 | Game screens draw through the UI layer | one UI library for tools and games, scaled and with the mouse |
| 2026-12-03 | Copies of entities go through reflection, never text | references remap and no value is lost |
| 2026-12-03 | The world keeps an id map; undo finds entities by `FEntityId` | an entity that comes back is found by its lasting id |
| 2026-12-03 | Only real view modes stay (Unlit, Wireframe); agent approvals removed | no buttons for systems that do not exist |
| 2026-12-03 | Moon Miner's rules live on behaviors; the run and the records stay subsystems | gameplay shows and is edited on the entity it is about |
| 2026-12-02 | Docs: a short guide per task and a short reference page per system; planning is a roadmap, a backlog and this table | the long pages were hard to search and to keep true |
| 2026-12-02 | Behaviors are scripts on entities; the entity owns them, the world schedules them | gameplay shows and is edited on the entity it is about |
| 2026-12-02 | A subsystem is a manager there is one of: per scene or per session | game-wide work has one home, found by type |
| 2026-12-02 | American spelling everywhere, `MBehavior` included | the coding standard |
| 2026-12-02 | Finish or remove a system before starting the next | no refactors under half-built systems |
| 2026-12-02 | Built for threads now: one owner per frame, rendering reads a snapshot, loading is request then result | work can move to other threads later without changing the systems around it |
| 2026-12-02 | Moon's own small job system; Box2D's tasks run on it | small, and the waiting thread helps with the work |
| 2026-12-02 | Each tool is laid out as UI (drawing only), Library (static functions) and one data struct | logic stays testable and out of the drawing |
| 2026-12-01 | Box2D for 2D physics, inside its own module; Box3D for 3D | a hard problem, solved well, MIT license; one style of API for both |
| 2026-12-01 | The transform is the truth; physics takes changes before each step and writes results after | one place to put an entity |
| 2026-12-01 | Physics runs in its own tick group, between `PrePhysics` and `PostPhysics`, in centimeters and degrees outside | gameplay steers before and reacts after; one unit conversion at one boundary |
| 2026-12-01 | Gravity is a scene setting, zero by default | a top-down scene has none |
| 2026-12-01 | (Replaced 2026-12-03 by Vulkan) The 3D renderer is Moon's own on SDL_GPU; shaders in Slang, compiled offline | SDL_GPU covers Vulkan, Direct3D 12 and Metal; the renderer above it is the part worth building |
| 2026-12-01 | One UI library, Dear ImGui under `SUI`, for tools and games | one library to learn; what players need grows in the layer |
| 2026-12-01 | No live C++ reload: rebuild, then a fast restart into the same scene; Lua later | patching running machine code is fragile |
| 2026-12-01 | Windows builds use GCC with MinGW-w64 | only GCC has C++26 reflection |
| 2026-12-01 | Only permissive licenses; notices ship with every program; no code copied from models | games made with the engine can ship anywhere |
| 2026-12-01 | Single-header libraries are fetched as single files, pinned by hash | no whole repositories in every build |
| 2026-12-01 | Classes: `F` for plain structs and static libraries, `M` for classes with state, `S` for classes that draw | the prefix says what a type is |
| 2026-12-01 | Files are named after their main type, prefix included | a file is found by its type's name |
| 2026-12-01 | Scenes, not levels; one file per entity, named by its id | two people can change two entities without a conflict |
| 2026-12-01 | Entities have a lasting `FEntityId`; components point at others with `FEntityRef` | ids survive saving, undo and Play |
| 2026-12-01 | Save writes only objects whose text changed | the deterministic writer makes comparing exact |
| 2026-12-01 | Play copies the edit world into a new play world; Stop throws it away; the play world keeps no history | the game changes its copy freely |
| 2026-12-01 | One command registry for menus, keys, the palette, the console and the CLI | people, scripts and agents get the same checks |
| 2026-12-01 | Undo keeps each touched entity's values as property text, before and after | property text is deterministic and already exists |
| 2026-12-01 | One drag in Details is one undo step | it is one action to the person making it |
| 2026-12-01 | Prefab instances save only their differences; prefabs nest; a scene can be placed as an instance | small files that follow the prefab |
| 2026-12-01 | One editor per project, `<Project>Editor`, built with its gameplay code | everything links statically |
| 2026-12-01 | One editor for 2D and 3D | a 2D scene is a 3D scene with an orthographic camera |
| 2026-12-01 | Moon Miner is the one example; it grows to use every engine feature | no second game to keep alive |
| 2026-11-30 | The engine owns the worlds and steps them, in tick groups: `PrePhysics`, `Physics`, `PostPhysics`, `Late` | the same order in the game, the editor's Play and tests |
| 2026-11-30 | Fixed steps, with frames blending the last two | deterministic simulation and tests, smooth motion |
| 2026-11-30 | EnTT inside the World module; no EnTT type in a function games use | storage is a detail games never see |
| 2026-11-30 | Reflection with C++26 annotations (`MPROPERTY`, `MSTRUCT`); no code generator | no generated files, no base class |
| 2026-11-30 | Coordinates: +X forward, +Y right, +Z up, centimeters; quaternions at run time | one convention for 2D and 3D |
| 2026-11-30 | Engine types in every public API (`TArray`, `FString`, `TOptional`…), never `std::` | one vocabulary, checked access |
| 2026-11-30 | Our own profiler, Insights, with trace macros that compile out of Shipping | one look with the tools; zero cost in shipped games |
| 2026-11-30 | The UI module sits below Engine; fonts and icons are compiled into programs | every program gets the style; no font files to find |
| 2026-11-30 | Standalone `Engine/` folder; games are separate projects with their own CMake file | the engine is shared by every game |
| 2026-11-30 | CMake and Ninja underneath, one declarative call per module | IDEs understand it; no second build system |
