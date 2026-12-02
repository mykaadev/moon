# Feature Catalogue

A catalogue of planned and possible features, larger than the [Backlog](../Backlog.md): the libraries Moon uses or may use, and one entry per feature with the same fields, so features can be compared and picked. Nothing here is built unless the [Stack status](../StackStatus.md) says so. When a feature is picked up, it moves to the [roadmap](../EngineGuide.md#14-roadmap) or a design page, as Backlog items do.

This page names other engines and products on purpose: what people already use shapes what they expect from Moon.

## Principles

- **Keep it simple.** Moon is not trying to have every feature. An entry is built in its smallest form that serves Moon Miner and the editor, and grows only when a game needs more.
- **Libraries are models first.** When a library is small (a single file, or a few thousand lines), Moon writes its own version and uses the library as a model: it reads how the library solves the problem, then writes a simpler version in Moon's style. No code is copied. Moon's version must work as well as the model and be at least as fast; when the model is faster, Moon's version learns why and does the same.
- **Licenses first.** Every library, model, font and asset follows [Licenses](../../Reference/Licenses.md): only permissive licenses, their texts shipped with every program, and no code copied from a model.
- **Only the files we need.** A library that ships as a single header or a few files is fetched as those files, not as its whole repository.
- **Large, hard libraries are used.** Moon uses a library only when it is large and solves a hard problem well, such as a platform layer, a physics engine, a shader compiler or a mesh optimizer.
- **One way to do each thing.** Each area has one choice, not a list of alternatives. Shaders are written in Slang. Tools and games share one UI library: Dear ImGui, under Moon's own UI layer. Gameplay is C++, with Lua as an option.

## Contents

- [Principles](#principles)
- [Tech stack](#tech-stack): [in use](#libraries-in-use), [toolchain](#toolchain), [candidates](#candidate-libraries)
- [How to read an entry](#how-to-read-an-entry)
- [Animation and tweening](#animation-and-tweening): [tween library](#tween-library), [curve editor](#curve-editor), [sprite flipbooks](#sprite-flipbook-animation), [skeletal animation](#skeletal-animation)
- [Rendering 2D](#rendering-2d): [tilemaps](#tilemaps), [2D lights and shadows](#2d-lights-and-shadows), [particles and VFX](#particles-and-vfx)
- [Rendering 3D](#rendering-3d): [PBR renderer](#3d-renderer-with-pbr-materials), [shaders](#shader-pipeline-and-hot-reload), [material editor](#node-graph-material-editor), [clustered lighting](#clustered-and-forward-lighting), [shadows](#shadows), [global illumination](#global-illumination-options), [frustum culling](#frustum-culling), [occlusion culling](#occlusion-culling), [LOD](#level-of-detail), [virtualized geometry](#virtualized-cluster-geometry), [GPU-driven rendering](#gpu-driven-rendering), [post-processing](#post-processing-stack), [render graph](#render-graph), [textures](#texture-compression-and-streaming)
- [Assets and content](#assets-and-content): [glTF import](#gltf-import), [hot reload](#hot-reload-of-assets), [cooking and packaging](#asset-cooking-and-packaging)
- [Physics and audio](#physics-and-audio): [3D physics](#3d-physics), [audio mixing and music](#audio-mixing-and-music)
- [Gameplay and AI](#gameplay-and-ai): [navigation](#navigation-meshes-and-pathfinding), [behaviour trees and state machines](#behaviour-trees-and-state-machines), [save games](#save-games), [localization](#localization)
- [Game UI and input](#game-ui-and-input): [runtime UI and HUD designer](#runtime-ui-and-hud-designer), [input remapping](#input-remapping-ui)
- [Tools and workflow](#tools-and-workflow): [test runner](#test-runner-and-automation), [profiling](#profiling), [plugins](#plugins-and-extensions), [project-less editor](#project-less-editor)
- [Later and decisions](#later-and-decisions): [networking](#networking), [scripting](#scripting)
- [Summary](#summary)

## Tech stack

### Libraries in use

Every external library in the build today, pinned by version and hash in `Engine/ThirdParty/ThirdParty.cmake`. [Guide 8](../../Guides/08-AddingAThirdPartyLibrary.md) shows how one is added.

| Library | What it is | Moon uses it for | License | Link |
| --- | --- | --- | --- | --- |
| SDL3 3.4 | a platform layer: windows, input, audio, 2D drawing, threads, dialogs | the window, keyboard, mouse and gamepad, the 2D renderer, PNG loading, audio streams, processes and file dialogs | zlib | [libsdl-org/SDL](https://github.com/libsdl-org/SDL) |
| Dear ImGui 1.93, docking branch | an immediate-mode UI library: the UI is drawn again each frame from code | every tool and debug panel, only through the [UI layer](../../Reference/UI.md) | MIT | [ocornut/imgui](https://github.com/ocornut/imgui) |
| toml++ 3.5 | a TOML parser | reading project, scene, prefab, settings and input files | MIT | [marzer/tomlplusplus](https://github.com/marzer/tomlplusplus) |
| EnTT 4.0 | an entity-component system (ECS): fast storage of components by entity | the storage inside `MWorld`, privately | MIT | [skypjack/entt](https://github.com/skypjack/entt) |
| stb_truetype | a single-file TrueType rasterizer | glyph textures for game text | public domain or MIT | [nothings/stb](https://github.com/nothings/stb) |
| doctest 2.5 | a small, fast unit test framework | every module's and game's tests | MIT | [doctest/doctest](https://github.com/doctest/doctest) |
| Box2D 3.2 | a 2D rigid-body physics engine | the [Physics2D](../../Reference/Physics2D.md) module | MIT | [erincatto/box2d](https://github.com/erincatto/box2d) |
| Inter 4.1 | a UI typeface | the UI text, as a subset compiled in | SIL OFL 1.1 | [rsms/inter](https://github.com/rsms/inter) |
| JetBrains Mono 2.304 | a monospaced typeface | code, ids and logs in the UI; Moon Miner's HUD | SIL OFL 1.1 | [JetBrains/JetBrainsMono](https://github.com/JetBrains/JetBrainsMono) |
| Lucide 1.84 | an icon set | the UI icons, as a subset compiled in | ISC | [lucide-icons/lucide](https://github.com/lucide-icons/lucide) |

### Toolchain

| Tool | Used for | Link |
| --- | --- | --- |
| GCC 16.2 with `-freflection` | C++26 with static reflection, which `MPROPERTY` needs | [gcc.gnu.org](https://gcc.gnu.org) |
| CMake and Ninja | the build under `engine_module` and the other calls | [cmake.org](https://cmake.org), [ninja-build.org](https://ninja-build.org) |
| RenderDoc | a GPU frame debugger, for the step 7 renderer | [renderdoc.org](https://renderdoc.org) |

### Candidate libraries

Libraries that planned work may bring in. None is in the build. **Use** means the library comes into the build with the work that needs it. **Model** means Moon writes its own, simpler version and reads the library only to learn from it, with no code copied ([Principles](#principles)).

| Library | What it is | For | License | Plan | Link |
| --- | --- | --- | --- | --- | --- |
| SDL_GPU | SDL3's GPU API: one thin layer over Vulkan, Direct3D 12 and Metal | the [3D renderer](#3d-renderer-with-pbr-materials) and the 2D renderer after it | zlib (part of SDL3) | use | [SDL3 GPU wiki](https://wiki.libsdl.org/SDL3/CategoryGPU) |
| Slang | a shading language and compiler, HLSL-compatible, with modules and generics; it compiles to SPIR-V, HLSL, DXIL, GLSL and Metal, and reflects shader inputs | every shader: the one shading language of the [shader pipeline](#shader-pipeline-and-hot-reload) | Apache 2.0 with LLVM exception | use | [shader-slang/slang](https://github.com/shader-slang/slang) |
| cgltf and jsmn | a single-file glTF 2.0 loader, and the small JSON tokenizer inside it | Moon's own glTF reader and JSON reader, for [glTF import](#gltf-import) | MIT, MIT | model | [jkuhlmann/cgltf](https://github.com/jkuhlmann/cgltf), [zserge/jsmn](https://github.com/zserge/jsmn) |
| meshoptimizer | mesh optimization: vertex cache, simplification, meshlets and cluster hierarchies | [LOD](#level-of-detail), [virtualized geometry](#virtualized-cluster-geometry), import | MIT | use | [zeux/meshoptimizer](https://github.com/zeux/meshoptimizer) |
| stb_dxt and bc7enc | BC1 to BC5 and BC7 texture encoders | Moon's own BC encoders at cook time, stored in KTX2, for [texture compression](#texture-compression-and-streaming) | public domain or MIT; MIT or Unlicense | model | [nothings/stb](https://github.com/nothings/stb), [richgel999/bc7enc](https://github.com/richgel999/bc7enc) |
| Basis Universal | a compressed texture format that turns into each GPU's format at load | only for a mobile or web target | Apache 2.0 | use, if needed | [BinomialLLC/basis_universal](https://github.com/BinomialLLC/basis_universal) |
| Box3D | Box2D's 3D sibling, by the same author | [3D physics](#3d-physics) | MIT | use | [erincatto/box3d](https://github.com/erincatto/box3d) |
| Recast and Detour | navigation mesh building (Recast) and path queries (Detour) | [navigation](#navigation-meshes-and-pathfinding) | zlib | use | [recastnavigation](https://github.com/recastnavigation/recastnavigation) |
| stb_vorbis | a single-file Ogg Vorbis decoder | Ogg Vorbis, the one compressed sound format; WAV stays Moon's own | public domain or MIT | use | [nothings/stb](https://github.com/nothings/stb) |
| msdfgen (core only) | multi-channel signed distance field fonts, sharp at any size | MSDF atlases built at cook time for the [game UI](#runtime-ui-and-hud-designer); its extensions (FreeType, TinyXML2, libpng) stay out | MIT | use | [Chlumsky/msdfgen](https://github.com/Chlumsky/msdfgen) |
| HarfBuzz | text shaping: turns text into positioned glyphs for any script | [localization](#localization), only for scripts that need shaping | Old MIT | use, later | [harfbuzz/harfbuzz](https://github.com/harfbuzz/harfbuzz) |
| Lua 5.5 | a small scripting language | optional [scripting](#scripting); bindings come from Moon's reflection | MIT | use, later | [lua.org](https://www.lua.org) |
| tweeny and LitMotion | a C++ tweening library, and a fast allocation-free one for Unity | the [tween library](#tween-library); PrimeTween and DOTween are studied only through their docs, since their licenses do not allow reading their code | MIT, MIT | model | [mobius3/tweeny](https://github.com/mobius3/tweeny), [annulusgames/LitMotion](https://github.com/annulusgames/LitMotion) |
| Clay | a single-header layout library: fixed, fit, grow and percent sizing, floating elements | the anchored layout that Moon's UI layer adds for [game UI](#runtime-ui-and-hud-designer) | zlib | model | [nicbarker/clay](https://github.com/nicbarker/clay) |
| enkiTS | a small task scheduler | Moon's own job system, later | zlib | model | [dougbinks/enkiTS](https://github.com/dougbinks/enkiTS) |
| imgui-node-editor | node graphs for Dear ImGui: nodes, pins, links, zoom and pan | the node-graph widget of the UI layer, for the [material editor](#node-graph-material-editor) and other graphs | MIT | model | [thedmd/imgui-node-editor](https://github.com/thedmd/imgui-node-editor) |
| imnodes | a smaller node-graph library for Dear ImGui | the same widget, as a second model | MIT | model | [Nelarius/imnodes](https://github.com/Nelarius/imnodes) |
| ImPlot | plots and charts for Dear ImGui | Insights graphs and the [curve editor](#curve-editor), drawn on the UI layer's canvas | MIT | model | [epezent/implot](https://github.com/epezent/implot) |
| ImGuizmo | gizmos, a curve editor (`ImCurveEdit`) and a sequencer for Dear ImGui | the [curve editor](#curve-editor) and timelines; Moon has its own gizmos | MIT | model | [CedricGuillemet/ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) |
| ozz-animation | skeletal animation runtime: sampling, blending, compression | [skeletal animation](#skeletal-animation) | MIT | model | [guillaumeblanc/ozz-animation](https://github.com/guillaumeblanc/ozz-animation) |
| miniaudio | a single-file audio library: devices, decoding, mixing, spatial sound | the mixer of [audio mixing and music](#audio-mixing-and-music); devices stay on SDL3 | public domain or MIT-0 | model | [mackron/miniaudio](https://github.com/mackron/miniaudio) |
| dmon and efsw | file watchers | the file watcher for [hot reload of assets](#hot-reload-of-assets) | BSD 2-clause, MIT | model | [septag/dmon](https://github.com/septag/dmon), [SpartanJ/efsw](https://github.com/SpartanJ/efsw) |
| Tracy and Optick | frame profilers with viewers | [Moon Insights](#profiling), which keeps its own viewer | BSD 3-clause, MIT | model | [wolfpld/tracy](https://github.com/wolfpld/tracy), [bombomby/optick](https://github.com/bombomby/optick) |
| BehaviorTree.CPP | a C++ behaviour tree library | [behaviour trees](#behaviour-trees-and-state-machines) | MIT | model | [BehaviorTree/BehaviorTree.CPP](https://github.com/BehaviorTree/BehaviorTree.CPP) |
| Effekseer | a particle effect runtime and editor | [particles](#particles-and-vfx) | MIT | model | [effekseer/Effekseer](https://github.com/effekseer/Effekseer) |
| sol2 | a C++ binding layer for Lua | how bindings can look; Moon generates its own from reflection | MIT | model | [ThePhD/sol2](https://github.com/ThePhD/sol2) |
| ENet | a small reliable UDP library | [networking](#networking) | MIT | model | [lsalzman/enet](https://github.com/lsalzman/enet) |

Left out on purpose, so there is one way to do each thing: other shader compilers (DXC, SPIRV-Cross, SDL_shadercross), because Slang covers them; ready-made game UI libraries (RmlUi, NoesisGUI); other script languages (LuaJIT, Luau, Wren, AngelScript); fastgltf and simdjson, FBX import, FreeType, ICU, a second physics engine, lightmap packing, GameNetworkingSockets and yojimbo. The [Tech Stack Evaluation](TechStackEvaluation.md) gives the reasons, area by area.

## How to read an entry

Every entry has the same fields.

| Field | Says |
| --- | --- |
| **What it is** | the feature in plain words |
| **Why Moon needs it** | which game or tool needs it, and what breaks or is impossible without it |
| **Who uses it and what they are used to** | how comparable engines present it, and the add-ons people buy for it; this is what users will look for |
| **Prior art and references** | links to libraries, docs, talks and papers |
| **Depends on** | what must exist first |
| **Rough size** | S (days), M (a week or two), L (a month), XL (several months) |
| **Suggested roadmap step** | the suggested [roadmap](../EngineGuide.md#14-roadmap) step, or "after V0.1" |

## Animation and tweening

### Tween library

- **What it is:** a tween changes a value from A to B over time along an easing function (a curve that shapes the change: slow start, overshoot, bounce). The library tweens any value: numbers, vectors, colors, rotations, and reflected properties by path, such as `Transform.Local.Location`. Tweens chain into **sequences** (one after another, or several at once, with gaps and callbacks) and **timelines** (tweens placed at times on tracks). Each tween has a handle to pause, resume, reverse, complete or kill it; it can loop (restart or ping-pong), wait, run on scaled or unscaled time, and in the fixed step or the frame. One library serves three users: gameplay (a door opens, a pickup bobs, the camera shakes), game UI (a menu slides in, a score pops) and the editor (panels fade, the viewport camera glides to a focused entity).
- **Why Moon needs it:** Moon Miner's "juice" (the small motions that make a game feel alive: the ore counter pulsing when ore is banked, the oxygen bar flashing when low, screen shake on a hit, the title screen easing in) is all written by hand today, or missing. Without a shared library every game and tool writes its own timers and lerps, each with its own bugs around pausing, cancelling and destroyed entities. The editor's transitions (Focus on Selection, view changes) need the same thing. Moon's library is written from scratch, not ported: it carries over what NsTween, an earlier tween plugin for Unreal, got right (a one-line call, safe handles, chaining). tweeny and LitMotion are its code models; PrimeTween and DOTween are studied only through their documentation and behaviour, because their licenses do not allow reading their code. PrimeTween is fast because a tween is a small handle into state kept in a pool sized ahead, callbacks take a target instead of capturing closures, and one loop updates every tween; Moon's version does the same in its own simpler code ([Tech Stack Evaluation](TechStackEvaluation.md#5-animation)) and builds it on Moon's own pieces: the world's tick groups, reflection for property paths, and deterministic fixed steps so tests can replay tweens bit for bit.
- **Who uses it and what they are used to:** Unity people expect **DOTween** (`transform.DOMove(...)`, sequences, `SetEase`), one of the most widely used add-ons on the Asset Store, with a paid Pro edition that adds a visual editor; **LeanTween** and **PrimeTween** (no per-tween memory allocations) are the other common choices, and **Feel** bundles tweens with camera shake and other "game feel" effects. Godot has a built-in `Tween` (`create_tween().tween_property(...)`, chained, with `set_trans` and `set_ease`). Unreal offers Blueprint **Timelines**, and many tween plugins on Fab, such as Horizon Tween and Fresh Cooked Tweens; BUITween animates UMG widgets. On the web, GSAP's timelines set the bar. What users look for: one-line calls, sequences, an easing picker with previews, tweens that stop safely when their object dies, no garbage, and pausing that works.
- **Prior art and references:** [DOTween](https://dotween.demigiant.com) ([Asset Store](https://assetstore.unity.com/packages/tools/animation/dotween-hotween-v2-27676), [Pro](https://assetstore.unity.com/packages/tools/animation/dotween-pro-32416)), [LeanTween](https://assetstore.unity.com/packages/tools/animation/leantween-3595), [PrimeTween](https://assetstore.unity.com/packages/tools/animation/primetween-high-performance-animations-and-sequences-252960), [Feel](https://assetstore.unity.com/packages/tools/particles-effects/feel-183370), [Godot Tween](https://docs.godotengine.org/en/stable/classes/class_tween.html), [Unreal Timelines](https://dev.epicgames.com/documentation/en-us/unreal-engine/timelines-in-unreal-engine), [Horizon Tween](https://www.fab.com/listings/3c888660-731e-4a8a-8f28-4e5ce2a54492), [Fresh Cooked Tweens](https://forums.unrealengine.com/t/fresh-cooked-tweens-im-open-source-ing-my-tweening-library-for-you-all/615810), [BUITween](https://github.com/benui-dev/UE-BUITween), [tweeny](https://github.com/mobius3/tweeny), [GSAP](https://gsap.com), Robert Penner's [easing equations](https://robertpenner.com/easing/), [easings.net](https://easings.net) (a visual cheat sheet).
- **Depends on:** the world's tick groups and subsystems (built); reflection paths (built); the [curve editor](#curve-editor) for custom easing and the timeline view; the [runtime UI](#runtime-ui-and-hud-designer) for UI tweens.
- **Rough size:** M for the runtime (easing, tweens, sequences, handles, a world subsystem, tests); M for the editor side (easing picker, timeline asset and preview).
- **Suggested roadmap step:** 4, runtime first, used by Moon Miner's HUD and juice; the timeline editor in 6.
- **Built:** `FEasing` (the standard easings) in Core, and `MTweens` in every world: tweens of numbers, vectors and colors with easings or curves, delays, loops and yoyo, entity ties, handles to cancel, complete and pause ([World](../../Reference/World.md#tweens-mtweens)). Not yet: sequences and timelines, tweens of reflected properties by path, the easing picker.

### Curve editor

- **What it is:** a curve is a list of keys (time, value) joined by constant, linear or cubic segments, with tangents that shape each joint. A curve asset holds one or more curves (a float, a vector, a color gradient). The curve editor is one widget to view and edit them: add, move and delete keys, drag tangents, box select, frame all, snap, and copy values; with several curves on one graph.
- **Why Moon needs it:** many systems need "a value that changes over a range" set by people, not code: custom easing for [tweens](#tween-library), animation tracks, [particle](#particles-and-vfx) size and color over life, material gradients, sound falloff with distance, and gameplay tuning (thrust over speed, damage over distance). Without it, each of those is a list of numbers in a TOML file, or a constant in C++ (as Moon Miner's tuning is today). The design canvas's audit lists the curve editor as missing.
- **Who uses it and what they are used to:** Unreal has one Curve Editor shared by Sequencer, Niagara, curve assets and animation curves. Unity's `AnimationCurve` field opens a small curve window anywhere in the Inspector, and the Animation window has a full one. Godot has a `Curve` resource with an inline editor. People expect the same keys and shortcuts everywhere, preset shapes, and the curve drawn right in the property row.
- **Prior art and references:** [Unreal Curve Editor](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-curve-editor-in-unreal-engine), [Unity AnimationCurve](https://docs.unity3d.com/ScriptReference/AnimationCurve.html), [Godot Curve](https://docs.godotengine.org/en/stable/classes/class_curve.html), [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) (`ImCurveEdit`), [ImPlot](https://github.com/epezent/implot).
- **Depends on:** a `FCurve` type in Core, reflected so it saves as property text; a property kind for curves in Details; the UI layer's canvas.
- **Rough size:** M (type, widget, Details row, asset); L with multi-curve editing and timelines.
- **Suggested roadmap step:** 6, among the asset editors; the `FCurve` type can come earlier, with the tween library.
- **Built:** `FCurve` in Core, the `Curve` property kind, and the curve editor as a Details field (`SUI::CurveField`); Moon Miner's view widens with speed through one. Not yet: several curves on one graph, dragged tangents, curve assets.

### Sprite flipbook animation

- **What it is:** a flipbook plays a list of frames from a sprite sheet (one image holding many pictures) at a set rate, with loops, per-frame durations and events on frames (play a footstep sound on frame 3). An animator picks the flipbook from the entity's state.
- **Why Moon needs it:** every 2D game with characters needs it. Moon Miner's thruster flame, ore sparkle and explosions are single pictures today; a side-view template is not possible without walk and jump animations. The design canvas has the Sprite and Flipbook editor boards ready.
- **Who uses it and what they are used to:** Unreal's Paper 2D has Flipbook assets, and **PaperZD** on Fab adds animation state machines on top. Godot has `AnimatedSprite2D` with `SpriteFrames`. Unity uses the Animator with sprite keyframes, and the 2D Animation package. Artists work in **Aseprite** and pack sheets with **TexturePacker**, so importers for both are what people look for (for example the Aseprite Wizard add-on for Godot).
- **Prior art and references:** [Paper 2D Flipbooks](https://dev.epicgames.com/documentation/en-us/unreal-engine/paper-2d-flipbooks-in-unreal-engine), [PaperZD](https://www.fab.com/listings/6664e3b5-e376-47aa-a0dd-f7bbbd5b93c0), [Godot AnimatedSprite2D](https://docs.godotengine.org/en/stable/classes/class_animatedsprite2d.html), [Godot 2D sprite animation](https://docs.godotengine.org/en/stable/tutorials/2d/2d_sprite_animation.html), [Aseprite](https://www.aseprite.org), [TexturePacker](https://www.codeandweb.com/texturepacker), [Godot Aseprite Wizard](https://github.com/viniciusgerevini/godot-aseprite-wizard), [2D Toolkit](https://assetstore.unity.com/packages/tools/sprite-management/2d-toolkit-908).
- **Depends on:** sprite sheets and slicing (a sprite asset with regions); typed asset references (`TAssetRef<T>`); the sprite and flipbook editors (step 6).
- **Rough size:** M (runtime and importer); M for the two editors.
- **Suggested roadmap step:** 4 for the runtime, used by Moon Miner's flame and explosions; the editors in 6.
- **Built:** `.flipbook` assets, the Flipbook component and the `MFlipbooks` subsystem, sprite regions in the renderer and the editor ([Flipbooks](../../Reference/Flipbooks.md)); Moon Miner's flame. Not yet: per-frame durations, frame events, the editor.

### Skeletal animation

- **What it is:** a mesh or a set of 2D parts bound to a skeleton of bones; animation clips move the bones, and the mesh follows (skinning). Clips blend, layer (run and shoot), and follow a state machine; inverse kinematics (IK) places feet on the ground or hands on a target.
- **Why Moon needs it:** a 3D sample (step 7) and the "3D Third Person" template in the [Backlog](../Backlog.md#tools) need a character that walks. 2D games use bones for smooth, cheap characters without hundreds of frames.
- **Who uses it and what they are used to:** Unreal has Animation Blueprints, Control Rig and IK Rig. Unity has Mecanim's Animator state machines, and **Final IK** is a long-time Asset Store bestseller. Godot has `AnimationTree` with state machines and blend spaces. For 2D, **Spine** is the common paid tool, and Unity's 2D Animation package does bones in the editor. Characters usually come from **Mixamo**-style libraries as glTF or FBX.
- **Prior art and references:** [ozz-animation](https://github.com/guillaumeblanc/ozz-animation), [Control Rig](https://dev.epicgames.com/documentation/en-us/unreal-engine/control-rig-in-unreal-engine), [Unity Mecanim](https://docs.unity3d.com/Manual/AnimationOverview.html), [Unity state machines](https://docs.unity3d.com/Manual/StateMachineBasics.html), [Final IK](https://assetstore.unity.com/packages/tools/animation/final-ik-14290), [Godot AnimationTree](https://docs.godotengine.org/en/stable/tutorials/animation/animation_tree.html), [Spine](https://www.esotericsoftware.com/spine-in-depth), [Unity 2D Animation](https://docs.unity3d.com/Packages/com.unity.2d.animation@10.1/manual/index.html).
- **Depends on:** the [3D renderer](#3d-renderer-with-pbr-materials) (skinning in a shader), [glTF import](#gltf-import), the [curve editor](#curve-editor), and a state machine (see [behaviour trees and state machines](#behaviour-trees-and-state-machines)).
- **Rough size:** XL (runtime, import, blending, state machine, editor).
- **Suggested roadmap step:** after 7; a first clip-playback slice can come with the 3D sample in 7.

## Rendering 2D

### Tilemaps

- **What it is:** a grid of tiles from a tileset (an image cut into equal cells), painted in layers, with collision and data per tile. One asset holds the whole map, as the [Engine Guide](../EngineGuide.md#8-one-file-per-object) asks for bulk data.
- **Why Moon needs it:** most 2D levels are tilemaps; the audit calls the tilemap painter "probably the most-used 2D tool". Placing walls one sprite at a time, as entities, does not scale past a small room.
- **Who uses it and what they are used to:** Godot's TileMap with terrains and per-tile physics; Unity's Tilemap with Rule Tiles; Unreal's Paper 2D tile maps. Many teams author in **Tiled** or **LDtk** and import.
- **Prior art and references:** [Godot TileMaps](https://docs.godotengine.org/en/stable/tutorials/2d/using_tilemaps.html), [Unity Tilemaps](https://docs.unity3d.com/Manual/tilemaps/tilemaps-landing.html), [Paper 2D tile maps](https://dev.epicgames.com/documentation/en-us/unreal-engine/paper-2d-tile-sets-and-tile-maps-in-unreal-engine), [Tiled](https://www.mapeditor.org), [LDtk](https://ldtk.io).
- **Depends on:** sprite sheets; draw batching; 2D physics chains for tile collision; the side-view plane for platformers.
- **Rough size:** L (runtime, collision, painter).
- **Suggested roadmap step:** 6, when a template or Moon Miner needs it.

### 2D lights and shadows

- **What it is:** point and spot lights in a 2D scene that tint and brighten sprites, with occluders that cast hard or soft shadows, and normal maps that give flat sprites depth.
- **Why Moon needs it:** a moon's dark side is a natural fit for Moon Miner: the ship's lamp lighting nearby rocks. The editor's Lit and Lighting view modes have nothing behind them until lights exist ([Backlog](../Backlog.md#authoring-and-editor)).
- **Who uses it and what they are used to:** Unity URP's 2D Renderer has 2D lights and Shadow Caster 2D; **Smart Lighting 2D** sells for more. Godot has `PointLight2D` with `LightOccluder2D`. Unreal's Paper 2D has none built in, so people use 3D lights on sprites.
- **Prior art and references:** [Unity 2D lighting](https://docs.unity3d.com/Manual/urp/Lights-2D-intro.html), [Godot 2D lights and shadows](https://docs.godotengine.org/en/stable/tutorials/2d/2d_lights_and_shadows.html), [Smart Lighting 2D](https://assetstore.unity.com/packages/tools/particles-effects/smart-lighting-2d-112535), Red Blob Games on [2D visibility](https://www.redblobgames.com/articles/visibility/).
- **Depends on:** the SDL_GPU renderer and shaders (the SDL 2D renderer has no custom shaders); light components in the World module.
- **Rough size:** M.
- **Suggested roadmap step:** 7, right after the 2D path moves onto SDL_GPU; Moon Miner uses it then.

### Particles and VFX

- **What it is:** an emitter spawns many small, short-lived particles and updates them each frame with modules: spawn rate and bursts, initial velocity, gravity, drag, size and color over life (curves), collision. Particles draw as sprites (2D) or quads, ribbons and meshes (3D), on the CPU first, later on the GPU for large counts.
- **Why Moon needs it:** Moon Miner's thruster exhaust, mining sparks, ore pickups and debris hits; every game needs dust, smoke and sparks. Without it each effect is hand-written code, as the flame is today.
- **Who uses it and what they are used to:** Unreal's **Niagara** (module stacks, GPU simulation), Unity's Particle System (Shuriken) and **VFX Graph**, Godot's `GPUParticles2D` and 3D particles. Effect packs such as **Cartoon FX** are among the most bought assets, so people expect ready-made presets and a preview that loops.
- **Prior art and references:** [Niagara overview](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-niagara-effects-for-unreal-engine), [Unity Particle System](https://docs.unity3d.com/Manual/class-ParticleSystem.html), [Unity VFX Graph](https://docs.unity3d.com/Packages/com.unity.visualeffectgraph@17.0/manual/index.html), [Godot GPUParticles2D](https://docs.godotengine.org/en/stable/classes/class_gpuparticles2d.html), [Godot 3D particles](https://docs.godotengine.org/en/stable/tutorials/3d/particles/index.html), [Effekseer](https://github.com/effekseer/Effekseer), [Cartoon FX Remaster](https://assetstore.unity.com/packages/vfx/particles/cartoon-fx-remaster-109565).
- **Depends on:** the [curve editor](#curve-editor); draw batching; the GPU renderer for GPU particles.
- **Rough size:** M for a CPU 2D emitter; L with the editor; XL with GPU simulation.
- **Suggested roadmap step:** 4 for a CPU emitter that Moon Miner uses; the particle editor in 7.

## Rendering 3D

### 3D renderer with PBR materials

- **What it is:** Moon's own renderer on SDL_GPU, as [decided](../EngineGuide.md#renderer): one camera with a view and a projection, meshes with physically based (PBR) materials. PBR describes a surface by base color, metalness and roughness, so it looks right under any light. The renderer extracts what to draw from the world each frame and never edits entities.
- **Why Moon needs it:** roadmap step 7's exit test is a 3D sample running beside the 2D games. The same renderer also replaces the SDL 2D path, so 2D gets shaders, lights and batching.
- **Who uses it and what they are used to:** every engine has a standard lit material: Unreal's default lit model, Unity URP's Lit shader, Godot's `StandardMaterial3D`. People expect a material with texture slots and sliders that works without writing a shader.
- **Prior art and references:** [SDL3 GPU](https://wiki.libsdl.org/SDL3/CategoryGPU), [Filament's PBR documentation](https://google.github.io/filament/Filament.html), [Real Shading in Unreal Engine 4](https://blog.selfshadow.com/publications/s2013-shading-course/) (SIGGRAPH 2013 course), [LearnOpenGL: PBR theory](https://learnopengl.com/PBR/Theory), [Godot StandardMaterial3D](https://docs.godotengine.org/en/stable/tutorials/3d/standard_material_3d.html), [Godot renderers](https://docs.godotengine.org/en/stable/tutorials/rendering/renderers.html).
- **Depends on:** the [shader pipeline](#shader-pipeline-and-hot-reload); [glTF import](#gltf-import); a camera component with a projection; `FTransform` (built).
- **Rough size:** XL.
- **Suggested roadmap step:** 7.

### Shader pipeline and hot reload

- **What it is:** shaders are written once in Slang, Moon's one shading language. Slang reads HLSL-style code, so HLSL examples carry over, and it compiles to SPIR-V (Vulkan), DXIL (Direct3D 12), Metal and GLSL. It also reflects each shader's inputs, so materials know their parameters. In development, a changed shader file recompiles and swaps in while the game runs.
- **Why Moon needs it:** SDL_GPU takes compiled shaders per backend; without a pipeline nothing draws. Hot reload keeps the change-and-look loop short. The Shader editor board is designed.
- **Who uses it and what they are used to:** Unreal compiles shaders in the background with a progress count and a shared cache; Unity compiles variants and shows pink shaders until they are ready; Godot compiles on load with a cache. People expect no stalls, clear errors pointing at the line, and no restarts.
- **Prior art and references:** [Slang](https://github.com/shader-slang/slang), [SDL3 GPU](https://wiki.libsdl.org/SDL3/CategoryGPU).
- **Depends on:** the SDL_GPU renderer; background tasks with progress (`FUITask`); [file watching](#hot-reload-of-assets); cooking for shipped shaders.
- **Rough size:** L.
- **Suggested roadmap step:** 7.

### Node-graph material editor

- **What it is:** a material built by connecting nodes (texture samples, math, parameters) in a graph instead of writing shader code; the graph turns into a shader. Material instances change only parameters, without recompiling.
- **Why Moon needs it:** artists and designers make materials without HLSL, and agents can edit a graph as data through commands. The MaterialEditor boards are designed. A node-graph widget also serves later graphs: behaviour trees, animation state machines, sound graphs.
- **Who uses it and what they are used to:** Unreal's Material Editor is the reference people know; Unity has **Shader Graph**, and **Amplify Shader Editor** is a long-time Asset Store bestseller; Godot has Visual Shaders. People expect live previews on each node, parameter promotion, and material instances.
- **Prior art and references:** [Unreal Material Editor](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-engine-material-editor-user-guide), [Unity Shader Graph](https://docs.unity3d.com/Packages/com.unity.shadergraph@17.0/manual/index.html), [Amplify Shader Editor](https://assetstore.unity.com/packages/tools/visual-scripting/amplify-shader-editor-68570), [Godot Visual Shaders](https://docs.godotengine.org/en/stable/tutorials/shaders/visual_shaders.html), [imgui-node-editor](https://github.com/thedmd/imgui-node-editor), [imnodes](https://github.com/Nelarius/imnodes).
- **Depends on:** the [PBR renderer](#3d-renderer-with-pbr-materials); the [shader pipeline](#shader-pipeline-and-hot-reload); a node-graph widget of Moon's own in the UI layer, modelled on imgui-node-editor and imnodes and kept small: nodes, pins, links, zoom, pan and selection.
- **Rough size:** L (graph widget, code generation, previews).
- **Suggested roadmap step:** 7 for parameter materials and instances; the node graph late in 7 or after V0.1.

### Clustered and forward+ lighting

- **What it is:** ways to draw many lights cheaply. Forward+ splits the screen into tiles and lists the lights touching each tile; clustered shading also splits by depth into 3D cells. Each pixel then shades only with its cell's lights.
- **Why Moon needs it:** plain forward rendering pays for every light on every object, so a scene with dozens of lamps slows down. Clustered forward keeps transparency and MSAA simple, which suits a small engine better than deferred rendering.
- **Who uses it and what they are used to:** Unreal has a deferred renderer and a forward renderer for VR; Unity URP offers Forward, Forward+ and Deferred paths; Godot's Forward+ renderer is clustered. Users see it as "how many lights can I have".
- **Prior art and references:** Ángel Ortiz, [A Primer on Efficient Rendering Algorithms and Clustered Shading](https://www.aortiz.me/2018/12/21/CG.html), [Unity URP rendering paths](https://docs.unity3d.com/Manual/urp/rendering-paths-comparison.html), [Unreal forward shading](https://dev.epicgames.com/documentation/en-us/unreal-engine/forward-shading-renderer-in-unreal-engine), [Godot renderers](https://docs.godotengine.org/en/stable/tutorials/rendering/renderers.html).
- **Depends on:** the [PBR renderer](#3d-renderer-with-pbr-materials); compute shaders in SDL_GPU.
- **Rough size:** M.
- **Suggested roadmap step:** after 7, when a scene has more lights than simple forward carries.

### Shadows

- **What it is:** shadow maps render the scene from each light's view to know what is hidden from it. Cascaded shadow maps split the sun's shadow into a few ranges, sharp near the camera and coarse far away; point and spot lights use their own maps.
- **Why Moon needs it:** a 3D scene without shadows looks floating and flat; the step 7 exit test needs at least a sun shadow.
- **Who uses it and what they are used to:** Unreal's Virtual Shadow Maps; cascades and soft shadows in Unity and Godot. People tune distance, resolution and bias, and expect no shimmering when the camera moves.
- **Prior art and references:** [Cascaded Shadow Maps](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps) (Microsoft), [Unreal Virtual Shadow Maps](https://dev.epicgames.com/documentation/en-us/unreal-engine/virtual-shadow-maps-in-unreal-engine), [Godot 3D lights and shadows](https://docs.godotengine.org/en/stable/tutorials/3d/lights_and_shadows.html).
- **Depends on:** the [PBR renderer](#3d-renderer-with-pbr-materials); [frustum culling](#frustum-culling) per cascade.
- **Rough size:** M for one directional cascade set; L with point and spot lights.
- **Suggested roadmap step:** 7.

### Global illumination options

- **What it is:** global illumination (GI) is light that bounces off surfaces before it reaches the eye. Options from cheap to costly: a flat ambient color and a sky; baked lightmaps (light computed offline into textures); light probes (points that store incoming light); screen-space GI; dynamic systems such as probe grids (DDGI), radiance cascades or Lumen.
- **Why Moon needs it:** rooms lit only by direct light look harsh. A small engine needs one cheap answer (ambient and probes, or baked lightmaps); "advanced global illumination" is [not for V0.1](../EngineGuide.md#15-not-for-v01).
- **Who uses it and what they are used to:** Unreal's **Lumen** is fully dynamic; Unity offers baked lightmaps and light probes, with paid bakers on the Asset Store; Godot has LightmapGI, VoxelGI and SDFGI. People expect a "bake" button and a choice between quality and speed.
- **Prior art and references:** [Godot global illumination](https://docs.godotengine.org/en/stable/tutorials/3d/global_illumination/index.html), [Lumen](https://dev.epicgames.com/documentation/en-us/unreal-engine/lumen-global-illumination-and-reflections-in-unreal-engine), [DDGI](https://jcgt.org/published/0008/02/01/) (JCGT 2019), [Radiance Cascades](https://github.com/Raikiri/RadianceCascadesPaper), [SIGGRAPH 2022 Advances course](https://advances.realtimerendering.com/s2022/index.html) (Lumen talk), [xatlas](https://github.com/jpcy/xatlas).
- **Depends on:** the [PBR renderer](#3d-renderer-with-pbr-materials); for baking, lightmap UVs and background tasks.
- **Rough size:** S for ambient and sky; L for baked lightmaps or probes; XL for dynamic GI.
- **Suggested roadmap step:** ambient and sky in 7; the rest after V0.1.

### Frustum culling

- **What it is:** skipping objects outside the camera's view volume (the frustum: six planes) by testing their bounding spheres or boxes before drawing.
- **Why Moon needs it:** without it, every object in the scene is sent to the GPU each frame, including those behind the camera; frame time grows with the whole world instead of what is visible. 2D needs it too, once scenes outgrow one screen.
- **Who uses it and what they are used to:** every engine does it silently; users only notice when it is missing. Unreal and Unity show culled counts in their stats.
- **Prior art and references:** Gribb and Hartmann, [Fast Extraction of Viewing Frustum Planes](https://www.gamedevs.org/uploads/fast-extraction-viewing-frustum-planes-from-world-view-projection-matrix.pdf), [Unreal visibility and occlusion culling](https://dev.epicgames.com/documentation/en-us/unreal-engine/visibility-and-occlusion-culling-in-unreal-engine).
- **Depends on:** bounds on renderable components; one camera with a projection.
- **Rough size:** S.
- **Suggested roadmap step:** 7.

### Occlusion culling

- **What it is:** skipping objects hidden behind others. Options: precomputed visibility (baked cells), a software depth buffer on the CPU, or hierarchical depth (Hi-Z) tests on the GPU, often in two passes: draw what was visible last frame, build the depth pyramid, then test the rest.
- **Why Moon needs it:** indoor and city scenes draw many hidden objects. It matters only once scenes are large, so it waits.
- **Who uses it and what they are used to:** Unity bakes occlusion with Umbra; Godot has baked occluders; Unreal uses hardware occlusion queries and Hi-Z, and Nanite does two-pass GPU culling.
- **Prior art and references:** [Unity occlusion culling](https://docs.unity3d.com/Manual/OcclusionCulling.html), [Godot occlusion culling](https://docs.godotengine.org/en/stable/tutorials/3d/occlusion_culling.html), [Unreal visibility and occlusion culling](https://dev.epicgames.com/documentation/en-us/unreal-engine/visibility-and-occlusion-culling-in-unreal-engine), Intel's [Masked Occlusion Culling](https://github.com/GameTechDev/MaskedOcclusionCulling) (archived), [niagara](https://github.com/zeux/niagara) (two-pass GPU culling, by the author of meshoptimizer).
- **Depends on:** [frustum culling](#frustum-culling); for the GPU path, [GPU-driven rendering](#gpu-driven-rendering).
- **Rough size:** L.
- **Suggested roadmap step:** after V0.1.

### Level of detail

- **What it is:** level of detail (LOD) draws simpler versions of a mesh when it is far away. LODs are made at import by simplifying the mesh, and picked by screen size, with a fade or a small bias to hide the switch.
- **Why Moon needs it:** distant objects with full detail waste triangles and cause aliasing. The static mesh viewer in the audit lists "LOD later".
- **Who uses it and what they are used to:** Unity's LOD Group, Godot's automatic mesh LOD, Unreal's automatic LOD generation; **Simplygon** for high-quality offline LODs.
- **Prior art and references:** [meshoptimizer](https://github.com/zeux/meshoptimizer) (simplifier), [Unity LOD](https://docs.unity3d.com/Manual/LevelOfDetail.html), [Godot mesh LOD](https://docs.godotengine.org/en/stable/tutorials/3d/mesh_lod.html), [Unreal automatic LOD generation](https://dev.epicgames.com/documentation/en-us/unreal-engine/static-mesh-automatic-lod-generation-in-unreal-engine), [Simplygon](https://www.simplygon.com).
- **Depends on:** [glTF import](#gltf-import); the static mesh viewer to inspect LODs.
- **Rough size:** M.
- **Suggested roadmap step:** late 7 or after V0.1.

### Virtualized cluster geometry

- **What it is:** a "Nanite-like" system. Each mesh is split at import into small clusters (meshlets) of about 64 to 128 triangles. Groups of clusters are simplified again and again into a hierarchy, a directed acyclic graph (DAG) of cluster LODs, built so that neighboring clusters of different detail meet without cracks. At run time the GPU walks the hierarchy, picks for each part of the mesh the coarsest clusters whose error is under a pixel, culls clusters against the frustum and a depth pyramid, and draws what is left, often with a software rasterizer for tiny triangles. Detail streams in by cluster pages.
- **Why Moon needs it:** it is not needed for V0.1. It is listed because it is the clearest goal for a long-term 3D path, and because its parts (meshlets, GPU culling, cluster LOD) are useful on their own. It makes very dense meshes and huge instance counts practical, and removes hand-made LODs.
- **Who uses it and what they are used to:** Unreal's **Nanite** is the reference; people now expect film-quality assets to "just work" in a scene. Bevy ships an experimental virtual geometry system, which shows that a smaller engine can do it.
- **Prior art and references:** [Nanite documentation](https://dev.epicgames.com/documentation/en-us/unreal-engine/nanite-virtualized-geometry-in-unreal-engine); Brian Karis, "A Deep Dive into Nanite Virtualized Geometry", [SIGGRAPH 2021 Advances course](https://advances.realtimerendering.com/s2021/index.html); meshoptimizer's [clusterizer](https://github.com/zeux/meshoptimizer) (`meshopt_buildMeshlets`, partitioning and simplification) with its demo [clusterlod.h](https://github.com/zeux/meshoptimizer/blob/master/demo/clusterlod.h) and `demo/nanite.cpp`, which build a cluster LOD hierarchy; Arseny Kapoulkine, [Meshlet size tradeoffs](https://zeux.io/2023/01/16/meshlet-size-tradeoffs/); [niagara](https://github.com/zeux/niagara); JMS55, [Virtual Geometry in Bevy 0.14](https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14/).
- **Depends on:** [GPU-driven rendering](#gpu-driven-rendering); [occlusion culling](#occlusion-culling) with a depth pyramid; [render graph](#render-graph); cooking into cluster pages; compute shaders (and mesh shaders where SDL_GPU offers them).
- **Rough size:** XL.
- **Suggested roadmap step:** after V0.1.

### GPU-driven rendering

- **What it is:** the GPU decides what to draw. Object data lives in GPU buffers; compute shaders cull instances (and clusters) and write indirect draw commands, so the CPU issues a few draws for the whole scene.
- **Why Moon needs it:** CPU draw submission becomes the limit with thousands of objects. It is the base of [virtualized geometry](#virtualized-cluster-geometry) and GPU [particles](#particles-and-vfx).
- **Who uses it and what they are used to:** large engines (Unreal, Frostbite, Assassin's Creed's engine) moved to it over the last decade; users see it only as "more objects".
- **Prior art and references:** Haar and Aaltonen, "GPU-Driven Rendering Pipelines", [SIGGRAPH 2015 Advances course](https://advances.realtimerendering.com/s2015/index.html); Graham Wihlidal, [Optimizing the Graphics Pipeline with Compute](https://www.gdcvault.com/play/1023109/Optimizing-the-Graphics-Pipeline-With) (GDC 2016); [niagara](https://github.com/zeux/niagara).
- **Depends on:** the [PBR renderer](#3d-renderer-with-pbr-materials); indirect draws and compute in SDL_GPU; [render graph](#render-graph).
- **Rough size:** L.
- **Suggested roadmap step:** after V0.1.

### Post-processing stack

- **What it is:** full-screen passes after the scene is drawn: tone mapping (bright HDR light into screen colors), exposure, bloom, color grading, vignette, anti-aliasing, depth of field, motion blur. A volume or a camera setting picks them.
- **Why Moon needs it:** HDR lighting needs tone mapping to look right at all; bloom and grading give a game its mood. 2D games use the same passes: Moon Miner's glowing ore would bloom.
- **Who uses it and what they are used to:** Unreal's Post Process Volume, Unity's Volume framework, Godot's Environment. People expect a stack of effects with on/off switches and blend volumes.
- **Prior art and references:** [Unreal post process effects](https://dev.epicgames.com/documentation/en-us/unreal-engine/post-process-effects-in-unreal-engine), [Godot environment and post-processing](https://docs.godotengine.org/en/stable/tutorials/3d/environment_and_post_processing.html), [LearnOpenGL: physically based bloom](https://learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom).
- **Depends on:** the SDL_GPU renderer; render targets in HDR formats; ideally the [render graph](#render-graph).
- **Rough size:** M for tone mapping, bloom and grading.
- **Suggested roadmap step:** 7.

### Render graph

- **What it is:** each frame, render passes declare what they read and write; the graph orders them, allocates and reuses transient textures, inserts barriers and drops passes nobody reads.
- **Why Moon needs it:** once there are shadows, lighting and post-processing, hand-ordered passes and texture lifetimes get fragile. A small graph keeps adding a pass cheap.
- **Who uses it and what they are used to:** Frostbite's FrameGraph started the idea; Unreal has the Render Dependency Graph (RDG); Unity's render pipelines use a render graph. Users do not see it; renderer authors do.
- **Prior art and references:** Yuriy O'Donnell, [FrameGraph: Extensible Rendering Architecture in Frostbite](https://www.gdcvault.com/play/1024612/FrameGraph-Extensible-Rendering-Architecture-in) (GDC 2017), Hans-Kristian Arntzen, [Render graphs and Vulkan: a deep dive](https://themaister.net/blog/2017/08/15/render-graphs-and-vulkan-a-deep-dive/), [Unreal RDG](https://dev.epicgames.com/documentation/en-us/unreal-engine/render-dependency-graph-in-unreal-engine).
- **Depends on:** the SDL_GPU renderer.
- **Rough size:** M for a simple one (ordering and transient textures).
- **Suggested roadmap step:** 7, kept small; grow it when passes grow.

### Texture compression and streaming

- **What it is:** GPU texture formats (BC on desktop, ASTC on mobile) keep textures compressed in video memory; cooking converts source PNGs into them, with mipmaps (smaller copies for distance). Streaming loads only the mip levels the camera needs.
- **Why Moon needs it:** uncompressed textures use four to eight times the memory and load slowly; shipped games should not read PNGs. Streaming matters only for large 3D worlds.
- **Who uses it and what they are used to:** Unreal compresses at import and streams by default (with streaming virtual texturing as an option); Unity picks formats per platform; Godot uses VRAM compression and Basis Universal.
- **Prior art and references:** [KTX](https://www.khronos.org/ktx/), [KTX-Software](https://github.com/KhronosGroup/KTX-Software), [Basis Universal](https://github.com/BinomialLLC/basis_universal), [Unity texture formats](https://docs.unity3d.com/Manual/texture-compression-formats.html), [Unreal texture streaming](https://dev.epicgames.com/documentation/en-us/unreal-engine/texture-streaming-in-unreal-engine), [Unreal streaming virtual texturing](https://dev.epicgames.com/documentation/en-us/unreal-engine/streaming-virtual-texturing-in-unreal-engine).
- **Depends on:** the SDL_GPU renderer; [cooking](#asset-cooking-and-packaging); import settings per texture.
- **Rough size:** M for compression and mips; L for streaming.
- **Suggested roadmap step:** compression in 8 with cooking; streaming after V0.1.

## Assets and content

### glTF import

- **What it is:** glTF 2.0 is the open format for 3D scenes: meshes, materials, skins, animations. Import turns a `.gltf` or `.glb` file into Moon assets (meshes, materials, textures, a prefab for the hierarchy), with settings for scale, axes and collision, and a `.meta` per source file.
- **Why Moon needs it:** without an importer there is no 3D content. glTF is free and well specified, and Blender exports it.
- **Who uses it and what they are used to:** Godot imports glTF as its main 3D format; Unreal imports glTF through Interchange; Unity uses packages. People expect drag-and-drop, reimport that keeps their changes, and a preview.
- **Prior art and references:** [glTF 2.0 specification](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html), [fastgltf](https://github.com/spnda/fastgltf), [cgltf](https://github.com/jkuhlmann/cgltf), [ufbx](https://github.com/ufbx/ufbx), [Unreal glTF import](https://dev.epicgames.com/documentation/en-us/unreal-engine/importing-gltf-files-into-unreal-engine), [Godot: importing 3D scenes](https://docs.godotengine.org/en/stable/tutorials/assets_pipeline/importing_3d_scenes/index.html).
- **Depends on:** mesh and material asset types; import settings and reimport (ImportDialog board); typed asset references.
- **Rough size:** L.
- **Suggested roadmap step:** 7.

### Hot reload of assets

- **What it is:** the editor and development games watch the `Content` folder; when a file changes on disk (a PNG saved from an image editor, a TOML edited by hand or by an agent), the asset reloads in place and everything that holds it sees the new version.
- **Why Moon needs it:** today assets load fresh only when the editor starts ([Editor review](../UI/EditorReview.md#menus-and-prompts)), so every art tweak needs a restart. Agents that edit files directly need the editor to notice. It is also the trigger for the "source file changed: reimport?" prompt on the ContextMenus board. This is about assets; live C++ hot reload stays [not for V0.1](../EngineGuide.md#15-not-for-v01).
- **Who uses it and what they are used to:** Godot and Unity reimport changed files when the editor gets focus; Unreal asks to reimport changed sources. For code, Unreal has Live Coding and C++ teams buy **Live++**.
- **Prior art and references:** [efsw](https://github.com/SpartanJ/efsw), [dmon](https://github.com/septag/dmon), [Unreal Live Coding](https://dev.epicgames.com/documentation/en-us/unreal-engine/using-live-coding-to-recompile-unreal-engine-applications-at-runtime), [Live++](https://liveplusplus.tech).
- **Depends on:** asset handles that can swap their payload (`TAssetHandle<T>`); import settings for reimport.
- **Rough size:** M.
- **Suggested roadmap step:** 6.
- **Built:** `MFileWatcher` (inotify, or stamps compared once a second), textures that swap their image in place, sounds and fonts that load fresh, prefabs read again, and editor documents that reopen ([Assets](../../Reference/Assets.md#files-changed-while-the-program-runs)). Not yet: handles for every asset type, Windows' own change events.

### Asset cooking and packaging

- **What it is:** cooking turns source assets (PNG, TOML scenes, Slang shaders, glTF) into versioned runtime data with a manifest from GUID to payload. Packaging puts the Shipping executable and the cooked data into a folder or archive that runs on a clean machine, with an icon, name and version. Validation runs first: broken references, missing startup scene, component schemas.
- **Why Moon needs it:** roadmap step 8's exit test exports a game with no manual steps. Today a shipped game would read source files and need the project folder.
- **Who uses it and what they are used to:** Unreal's cook and package; Godot's export templates and `.pck` files; Unity's build settings and Addressables. People expect one button, a report of what was included and why, and repeatable builds.
- **Prior art and references:** [Unreal cooking](https://dev.epicgames.com/documentation/en-us/unreal-engine/cooking-content-in-unreal-engine), [Unreal packaging](https://dev.epicgames.com/documentation/en-us/unreal-engine/packaging-your-project), [Godot exporting](https://docs.godotengine.org/en/stable/tutorials/export/exporting_projects.html), [Unity Addressables](https://docs.unity3d.com/Packages/com.unity.addressables@2.3/manual/index.html).
- **Depends on:** binary serialization (`FArchive`); [texture compression](#texture-compression-and-streaming); the shader pipeline; the Ship board.
- **Rough size:** L.
- **Suggested roadmap step:** 8.

## Physics and audio

### 3D physics

- **What it is:** rigid bodies, colliders (boxes, spheres, capsules, convex hulls, meshes), queries and character movement in 3D, on Box3D as [decided](../EngineGuide.md#physics), mirroring the Physics2D module's design.
- **Why Moon needs it:** the step 7 exit test and the 3D third-person template need things that fall and collide.
- **Who uses it and what they are used to:** Unreal's Chaos, Unity's PhysX and Havok, Godot's Jolt integration. People expect a character controller that climbs steps and slopes, layers and masks, and debug drawing.
- **Prior art and references:** [Box3D](https://github.com/erincatto/box3d), [Jolt Physics](https://github.com/jrouwe/JoltPhysics), Moon's own [2D physics design](../Decisions/Physics2D.md).
- **Depends on:** `FTransform` and `FQuat` (built); 3D debug drawing; the 3D renderer to see it.
- **Rough size:** L.
- **Suggested roadmap step:** 7.

### Audio mixing and music

- **What it is:** groups (buses) such as music, effects and voice with their own volumes and effects; music streamed from compressed files (Ogg, FLAC, MP3) rather than loaded whole; sounds placed in the world that pan and fade with distance; loops that pause with the world.
- **Why Moon needs it:** Moon Miner's loops keep humming while Play is paused ([Backlog](../Backlog.md#moon-miner)), its volumes are constants, and it has no music. A settings menu needs separate music and effects volumes. The [Audio reference](../../Reference/Audio.md#what-comes-next) lists these as next.
- **Who uses it and what they are used to:** Unity's Audio Mixer, Unreal's MetaSounds and submixes, Godot's audio buses; larger teams use **FMOD** or **Wwise**. People expect a mixer view with meters, snapshots and ducking (lowering music under dialogue).
- **Prior art and references:** [miniaudio](https://github.com/mackron/miniaudio), [dr_libs](https://github.com/mackron/dr_libs), [SDL3 audio](https://wiki.libsdl.org/SDL3/CategoryAudio), [Unity Audio Mixer](https://docs.unity3d.com/Manual/AudioMixer.html), [MetaSounds](https://dev.epicgames.com/documentation/en-us/unreal-engine/metasounds-in-unreal-engine), [Godot audio buses](https://docs.godotengine.org/en/stable/tutorials/audio/audio_buses.html), [FMOD](https://www.fmod.com), [Wwise](https://www.audiokinetic.com/en/wwise/overview/).
- **Depends on:** the audio module (built); a decision between growing the SDL3 path and bringing in miniaudio; the SoundEditor board.
- **Rough size:** M.
- **Suggested roadmap step:** 4; Moon Miner gets music and pausing loops.

## Gameplay and AI

### Navigation meshes and pathfinding

- **What it is:** a navigation mesh (navmesh) is a set of walkable polygons built from the level's geometry; pathfinding (A*) finds a route across it, and steering follows the route while avoiding others. 2D games often use a grid instead.
- **Why Moon needs it:** any game with enemies or units that walk around walls. Moon Miner has none today; mining drones or hostile ships would be its first use.
- **Who uses it and what they are used to:** Unreal's NavMesh with a debug view (press P); Unity's AI Navigation package, with **A\* Pathfinding Project** as a bestselling replacement; Godot's NavigationServer. People expect automatic baking, agents of several sizes, and links for jumps and doors.
- **Prior art and references:** [Recast and Detour](https://github.com/recastnavigation/recastnavigation), [Unreal navigation](https://dev.epicgames.com/documentation/en-us/unreal-engine/basic-navigation-in-unreal-engine), [Unity AI Navigation](https://docs.unity3d.com/Packages/com.unity.ai.navigation@2.0/manual/index.html), [A* Pathfinding Project](https://arongranberg.com/astar/) ([Asset Store](https://assetstore.unity.com/packages/tools/ai/a-pathfinding-project-pro-87744)), [Godot navigation](https://docs.godotengine.org/en/stable/tutorials/navigation/navigation_introduction_3d.html), Red Blob Games' [introduction to A*](https://www.redblobgames.com/pathfinding/a-star/introduction.html).
- **Depends on:** level geometry (tilemaps or meshes); debug drawing (built); background tasks for baking.
- **Rough size:** M for a 2D grid with A*; L for navmeshes.
- **Suggested roadmap step:** after V0.1, or 4 for a grid if Moon Miner gains enemies.

### Behaviour trees and state machines

- **What it is:** two ways to structure AI and game logic as data. A finite state machine has states (Idle, Chase, Attack) and transitions with conditions. A behaviour tree is a tree of tasks and decisions (sequence, selector, condition, action) ticked each step, which reacts well to changes. Both are edited as graphs.
- **Why Moon needs it:** enemy logic written as `if` chains in C++ is hard to read, tune or debug. Data-driven AI shows its active state live in the editor, and agents can author it through commands. The same state-machine core serves animation and game states (Moon Miner's title, playing and game over).
- **Who uses it and what they are used to:** Unreal's Behavior Trees and **State Tree**; Unity has no built-in tree, so **Behavior Designer** and **NodeCanvas** are bestsellers; Godot users install **LimboAI** or **Beehave**. People expect a graph view with the running node highlighted, a blackboard (shared variables), and reusable subtrees.
- **Prior art and references:** [Unreal Behavior Trees](https://dev.epicgames.com/documentation/en-us/unreal-engine/behavior-trees-in-unreal-engine), [Unreal State Tree](https://dev.epicgames.com/documentation/en-us/unreal-engine/state-tree-in-unreal-engine), [Behavior Designer](https://assetstore.unity.com/packages/tools/behavior-ai/behavior-designer-behavior-trees-for-everyone-15277), [NodeCanvas](https://assetstore.unity.com/packages/tools/visual-scripting/node-canvas-14914), [LimboAI](https://github.com/limbonaut/limboai), [Beehave](https://github.com/bitbrain/beehave), [BehaviorTree.CPP](https://github.com/BehaviorTree/BehaviorTree.CPP), [Game Programming Patterns: State](https://gameprogrammingpatterns.com/state.html), [Behavior trees for AI: how they work](https://www.gamedeveloper.com/programming/behavior-trees-for-ai-how-they-work), [Game AI Pro](https://www.gameaipro.com) (free chapters).
- **Depends on:** reflection (built) for task parameters; the node-graph widget; [navigation](#navigation-meshes-and-pathfinding) for movement tasks.
- **Rough size:** M for a state machine; L for behaviour trees with an editor.
- **Suggested roadmap step:** after V0.1; a code-only state machine can come in 4 for Moon Miner's game states.

### Save games

- **What it is:** writing the player's progress to disk and reading it back: chosen properties of chosen entities and subsystems, with a version, in slots, written safely (a temporary file, then a rename), to the platform's save folder.
- **Why Moon needs it:** Moon Miner's best score lives in a session subsystem and is lost when the game closes. The `SaveGame` specifier already exists in [reflection](../../Reference/Reflection.md#specifiers), and property text can write only `SaveGame` properties, but nothing uses it. The format and location are an [open decision](../EngineGuide.md#16-open-decisions).
- **Who uses it and what they are used to:** Unreal's `USaveGame` objects; Godot's guide to saving with `FileAccess`; Unity users buy **Easy Save**, one of the best-known Asset Store tools. People expect save slots, autosave, versioning, and cloud saves on stores.
- **Prior art and references:** [Unreal saving and loading](https://dev.epicgames.com/documentation/en-us/unreal-engine/saving-and-loading-your-game-in-unreal-engine), [Godot saving games](https://docs.godotengine.org/en/stable/tutorials/io/saving_games.html), [Easy Save](https://assetstore.unity.com/packages/tools/utilities/easy-save-the-complete-save-game-data-serializer-system-768).
- **Depends on:** reflection and property text (built); `FPlatformPaths` (built); schema versions.
- **Rough size:** S for a first version; M with slots and versions.
- **Suggested roadmap step:** 4; Moon Miner keeps its best score between runs.

### Localization

- **What it is:** showing a game's text in several languages: strings referred to by key, tables per language, plurals and formatted numbers, fonts with the needed glyphs, right-to-left text, and a tool to collect strings and send them to translators.
- **Why Moon needs it:** any game sold beyond one market. The audit lists it as not V0.1, with one rule for now: keep player-facing strings in one place, so it stays possible. Moon Miner's HUD strings are in code today.
- **Who uses it and what they are used to:** Unreal's Localization Dashboard with `FText`; Unity's Localization package, with **I2 Localization** as the long-time paid choice; Godot's TranslationServer with CSV or gettext. People expect a string table editor, a preview language switch and pseudo-localization (fake long text to find layout bugs).
- **Prior art and references:** [Unreal localization tools](https://dev.epicgames.com/documentation/en-us/unreal-engine/localization-tools-in-unreal-engine), [Unity Localization](https://docs.unity3d.com/Packages/com.unity.localization@1.5/manual/index.html), [I2 Localization](https://assetstore.unity.com/packages/tools/localization/i2-localization-14884), [Godot internationalization](https://docs.godotengine.org/en/stable/tutorials/i18n/internationalizing_games.html), [Project Fluent](https://projectfluent.org), [HarfBuzz](https://github.com/harfbuzz/harfbuzz).
- **Depends on:** [runtime UI](#runtime-ui-and-hud-designer) text; data assets for string tables; fonts beyond Latin.
- **Rough size:** L.
- **Suggested roadmap step:** after V0.1.

## Game UI and input

### Runtime UI and HUD designer

- **What it is:** the in-game UI (menus, HUDs, dialogs) as data: widgets laid out with anchors and layout boxes, styled, bound to game values, animated by [tweens](#tween-library), navigable by gamepad; and an editor to design it (the HUDDesigner board). It uses the same UI library as the editor: Dear ImGui, under Moon's own UI layer. The layer adds what players need and Dear ImGui lacks: anchored layout with Clay's sizing rules as the model, style assets, values that tweens change before drawing, game-like gamepad focus with a back stack, and widget assets (data) that the layer reads and draws each frame, so the designer edits screens as data ([decision](TechStackEvaluation.md#decided)).
- **Why Moon needs it:** Moon Miner's HUD colors, layout and key names are in C++ ([Backlog](../Backlog.md#moon-miner)), so art changes need a rebuild and the hints do not follow rebinding. Every game needs menus, and the [input remapping UI](#input-remapping-ui) and settings menus need widgets.
- **Who uses it and what they are used to:** Unreal's **UMG** with the Widget Designer, and Common UI for gamepad navigation; Unity's UI Toolkit (and the older uGUI); Godot's Control nodes. Middleware such as **Noesis GUI** (XAML) exists for engines without one. People expect anchors that scale to any screen, a preview at several resolutions, and data binding.
- **Prior art and references:** [UMG quick start](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-ui-designer-quick-start-guide-in-unreal-engine), [Common UI](https://dev.epicgames.com/documentation/en-us/unreal-engine/common-ui-plugin-for-advanced-user-interfaces-in-unreal-engine), [Unity UI Toolkit](https://docs.unity3d.com/Manual/UIElements.html), [Godot UI](https://docs.godotengine.org/en/stable/tutorials/ui/index.html), [Slate](https://dev.epicgames.com/documentation/en-us/unreal-engine/slate-user-interface-programming-framework-for-unreal-engine), [Noesis GUI](https://www.noesisengine.com), [msdfgen](https://github.com/Chlumsky/msdfgen).
- **Depends on:** the UI layer (built, for tools; it needs to draw in the game's window and with the game's fonts); the renderer's text and images (built, 2D); typed asset references; the tween library; input actions for navigation (built).
- **Rough size:** L for the runtime; L for the designer.
- **Suggested roadmap step:** 4 for the runtime and Moon Miner's HUD as data; the designer in 6.
- **Built:** widget and style assets, anchored layout, bindings, focusable buttons for keys and gamepads, and reloading while the game runs ([Game UI](../../Reference/GameUI.md)); Moon Miner's HUD and menus use them. Not yet: the designer, rows and columns, scaling, mouse, drawing through the UI layer.

### Input remapping UI

- **What it is:** a settings screen where players rebind actions to keys and buttons, see conflicts, and keep their bindings in a user layer on top of the game's `.input` files; plus glyphs that show the right button for the device in use.
- **Why Moon needs it:** players expect it, and some need it for accessibility. The [Backlog](../Backlog.md#gameplay-and-input) has "players rebinding controls"; the editor already rebinds its own shortcuts.
- **Who uses it and what they are used to:** Unreal's Enhanced Input with player-mappable keys; Unity's Input System with interactive rebinding, and **Rewired** as the long-time Asset Store choice; Godot's `InputMap` changed from code. People expect conflict warnings, reset to defaults, and per-device glyphs.
- **Prior art and references:** [Unreal Enhanced Input](https://dev.epicgames.com/documentation/en-us/unreal-engine/enhanced-input-in-unreal-engine), [Unity Input System bindings](https://docs.unity3d.com/Packages/com.unity.inputsystem@1.11/manual/ActionBindings.html), [Rewired](https://guavaman.com/projects/rewired/), [Godot input examples](https://docs.godotengine.org/en/stable/tutorials/inputs/input_examples.html).
- **Depends on:** input actions (built); a user layer for `.input` files; the [runtime UI](#runtime-ui-and-hud-designer).
- **Rough size:** M.
- **Suggested roadmap step:** 4, after the runtime UI; Moon Miner's options screen.

## Tools and workflow

### Test runner and automation

- **What it is:** a panel (TestRunner board) that lists the test suites, runs unit tests, smoke runs and recorded autopilot runs over `Build.sh --test`, shows results and logs, and compares screenshots against approved ones; the same results as a file for continuous integration.
- **Why Moon needs it:** the suites and `-Play -Seed -Autopilot` exist, but results live in a terminal. Screenshot compare would catch drawing changes that unit tests cannot. Agents need a structured result to decide what to fix. It is in the [Backlog](../Backlog.md#tools).
- **Who uses it and what they are used to:** Unreal's Session Frontend and Automation Test Framework (with Gauntlet for device runs); the Unity Test Framework in the Test Runner window; **GUT** for Godot. People expect run-on-save, filtering, and a click from a failure to the line.
- **Prior art and references:** [Unreal Automation Test Framework](https://dev.epicgames.com/documentation/en-us/unreal-engine/automation-test-framework-in-unreal-engine), [Unity Test Framework](https://docs.unity3d.com/Packages/com.unity.test-framework@1.4/manual/index.html), [GUT](https://github.com/bitwes/Gut), [doctest](https://github.com/doctest/doctest).
- **Depends on:** a result format from the test programs; background tasks; screenshots (built).
- **Rough size:** M.
- **Suggested roadmap step:** 6, or 8 with the agent workflow.

### Profiling

- **What it is:** the rest of [Moon Insights](../Decisions/Insights.md#what-comes-next): channels switched at run time, `.mtrace` files, the standalone viewer, live streaming from a running game, GPU zones, and memory tracking.
- **Why Moon needs it:** the overlay panel answers "what happened in the last 600 frames"; it cannot compare sessions, look at a shipped build, or show GPU time. The step 7 renderer needs GPU zones from the start.
- **Who uses it and what they are used to:** Unreal Insights; the Unity Profiler and Memory Profiler; Godot's built-in profiler; C++ teams use **Tracy**, **Optick** or **Superluminal**. People expect a timeline, flame graphs, frame comparisons, and a click from a hitch to its cause.
- **Prior art and references:** [Unreal Insights](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-insights-in-unreal-engine), [Unity Profiler](https://docs.unity3d.com/Manual/Profiler.html), [Godot profiler](https://docs.godotengine.org/en/stable/tutorials/scripting/debug/the_profiler.html), [Tracy](https://github.com/wolfpld/tracy), [Optick](https://github.com/bombomby/optick), [Superluminal](https://superluminal.eu), [ImPlot](https://github.com/epezent/implot).
- **Depends on:** the capture API (built); the UI layer (built); timestamp queries in SDL_GPU for GPU zones.
- **Rough size:** L.
- **Suggested roadmap step:** 6 for files and the viewer; GPU zones in 7.

### Plugins and extensions

- **What it is:** a plugin is a package of optional modules (runtime, editor, or both) with a TOML descriptor, registered explicitly and linked statically, as the [Engine Guide](../EngineGuide.md#9-configuration-and-plugins) plans; plus extension points: menus, panels, asset types, importers, commands and Details rows a plugin can add. A plugin manager lists and enables them; enabling one needs a rebuild.
- **Why Moon needs it:** features such as the tween library, AI or a tilemap importer should be optional, so a game links only what it uses. Without extension points every tool change edits the editor itself.
- **Who uses it and what they are used to:** Unreal's `.uplugin` plugins and the Fab marketplace; Godot's GDExtension and the Asset Library; Unity's Package Manager and the Asset Store. A plugin marketplace is [not for V0.1](../EngineGuide.md#15-not-for-v01).
- **Prior art and references:** [Unreal plugins](https://dev.epicgames.com/documentation/en-us/unreal-engine/plugins-in-unreal-engine), [godot-cpp](https://github.com/godotengine/godot-cpp) (GDExtension bindings), [Godot Asset Library](https://godotengine.org/asset-library/asset), [Fab](https://www.fab.com).
- **Depends on:** menu extension points (`FUIMenus::Extend`); the build calls (built); a descriptor format.
- **Rough size:** M.
- **Suggested roadmap step:** 8.

### Project-less editor

- **What it is:** an editor that opens without a game project, to edit engine content (templates, engine materials, the UI style) or browse projects. Today each project builds its own `<Project>Editor` with its gameplay modules linked in.
- **Why Moon needs it:** engine content has no editor today; the [Backlog](../Backlog.md#kept-from-earlier-steps) asks for a decision before step 6. The cost: an editor without a game's components cannot open its scenes, so it is a narrow tool.
- **Who uses it and what they are used to:** Godot's Project Manager opens before any project; Unreal and Unity always open a project, with a launcher or hub in front. Moon's Launcher already plays the hub's part.
- **Prior art and references:** [Godot Project Manager](https://docs.godotengine.org/en/stable/tutorials/editor/project_manager.html).
- **Depends on:** a decision; the editor program built without gameplay modules.
- **Rough size:** S to build; the decision is the real work.
- **Suggested roadmap step:** a decision before 6.

## Later and decisions

### Networking

- **What it is:** multiplayer over a network: connections, reliable and unreliable messages, replication of entity state, client prediction and server reconciliation, lobbies.
- **Why Moon needs it:** Moon does not need it for V0.1: networking is [not for V0.1](../EngineGuide.md#15-not-for-v01). It is listed so that choices made now (deterministic fixed steps, entity ids, commands) do not close the door.
- **Who uses it and what they are used to:** Unreal's built-in replication; Unity's Netcode for GameObjects, with **Mirror**, **FishNet** and **Photon Fusion** as common add-ons; Godot's high-level multiplayer API. People expect replicated properties marked in code, RPCs, and a way to test two clients on one machine.
- **Prior art and references:** [Unreal networking](https://dev.epicgames.com/documentation/en-us/unreal-engine/networking-and-multiplayer-in-unreal-engine), [Unity Netcode for GameObjects](https://docs.unity3d.com/Packages/com.unity.netcode.gameobjects@2.0/manual/index.html), [Mirror](https://mirror-networking.com), [Photon Fusion](https://assetstore.unity.com/packages/tools/network/photon-fusion-267958), [Godot multiplayer](https://docs.godotengine.org/en/stable/tutorials/networking/high_level_multiplayer.html), [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets), [ENet](https://github.com/lsalzman/enet), [yojimbo](https://github.com/mas-bandwidth/yojimbo).
- **Depends on:** a reflection specifier for replicated properties; deterministic simulation (partly there).
- **Rough size:** XL.
- **Suggested roadmap step:** after V0.1. Not for V0.1.

### Scripting

- **What it is:** gameplay is written in C++. A change to C++ means a rebuild, then a **fast restart** that reopens the same scene and selection, so the loop stays short. There is no live C++ reload ([why](TechStackEvaluation.md#decided)). Later, **Lua** may come in for small scripts (level events, UI logic, mods), with bindings generated from Moon's reflection and scripts that reload while the game runs.
- **Why Moon needs it:** a fast restart removes most of the cost of a rebuild without the risks of swapping machine code in a running program. Lua gives a sandbox for mods and quick scripts, where a script error cannot take the editor down, and its scripts reload safely because the Lua VM owns every reference to them.
- **Who uses it and what they are used to:** Unreal has C++ with Live Coding (which changes function bodies only), plus Blueprints; Unity uses C# with domain reloads; Godot has GDScript; Roblox and many studios embed Lua. People expect a change to show in seconds, and errors that point at the line.
- **Prior art and references:** [Lua](https://www.lua.org), [sol2](https://github.com/ThePhD/sol2) (a model for bindings).
- **Depends on:** reflection (built), so bindings need no hand-written glue; the command registry (built) for what scripts may do; the editor remembering the open scene and selection across a restart.
- **Moon Miner stays C++.** Its code is never converted to Lua. If Lua comes in, a second, Lua version of Moon Miner may sit beside the C++ one, so the two can be compared.
- **Built:** the fast restart, as Rebuild and Restart Editor ([Editor](../../Reference/Editor.md#restarting-after-a-code-change)).
- **Rough size:** S for the fast restart; M for Lua with generated bindings and reloading.
- **Suggested roadmap step:** the fast restart in 6, with the editor; Lua after V0.1.

## Summary

| Entry | Area | Size | Step |
| --- | --- | --- | --- |
| [Tween library](#tween-library) | animation | M + M | 4; editor 6 |
| [Curve editor](#curve-editor) | animation, editor | M–L | 6 |
| [Sprite flipbook animation](#sprite-flipbook-animation) | animation, 2D | M + M | 4; editors 6 |
| [Skeletal animation](#skeletal-animation) | animation, 3D | XL | after 7 |
| [Tilemaps](#tilemaps) | 2D | L | 6 |
| [2D lights and shadows](#2d-lights-and-shadows) | 2D | M | 7 |
| [Particles and VFX](#particles-and-vfx) | 2D, 3D | M–XL | 4; editor 7 |
| [3D renderer with PBR materials](#3d-renderer-with-pbr-materials) | 3D | XL | 7 |
| [Shader pipeline and hot reload](#shader-pipeline-and-hot-reload) | 3D | L | 7 |
| [Node-graph material editor](#node-graph-material-editor) | 3D, editor | L | 7 or after |
| [Clustered and forward+ lighting](#clustered-and-forward-lighting) | 3D | M | after 7 |
| [Shadows](#shadows) | 3D | M–L | 7 |
| [Global illumination options](#global-illumination-options) | 3D | S–XL | ambient 7; rest after V0.1 |
| [Frustum culling](#frustum-culling) | 3D | S | 7 |
| [Occlusion culling](#occlusion-culling) | 3D | L | after V0.1 |
| [Level of detail](#level-of-detail) | 3D | M | late 7 or after |
| [Virtualized cluster geometry](#virtualized-cluster-geometry) | 3D | XL | after V0.1 |
| [GPU-driven rendering](#gpu-driven-rendering) | 3D | L | after V0.1 |
| [Post-processing stack](#post-processing-stack) | 3D, 2D | M | 7 |
| [Render graph](#render-graph) | 3D | M | 7 |
| [Texture compression and streaming](#texture-compression-and-streaming) | assets | M–L | 8; streaming after |
| [glTF import](#gltf-import) | assets | L | 7 |
| [Hot reload of assets](#hot-reload-of-assets) | assets, editor | M | 6 |
| [Asset cooking and packaging](#asset-cooking-and-packaging) | shipping | L | 8 |
| [3D physics](#3d-physics) | physics | L | 7 |
| [Audio mixing and music](#audio-mixing-and-music) | audio | M | 4 |
| [Navigation meshes and pathfinding](#navigation-meshes-and-pathfinding) | AI | M–L | after V0.1 |
| [Behaviour trees and state machines](#behaviour-trees-and-state-machines) | AI | M–L | after V0.1 |
| [Save games](#save-games) | gameplay | S–M | 4 |
| [Localization](#localization) | gameplay, UI | L | after V0.1 |
| [Runtime UI and HUD designer](#runtime-ui-and-hud-designer) | game UI | L + L | 4; designer 6 |
| [Input remapping UI](#input-remapping-ui) | input | M | 4 |
| [Test runner and automation](#test-runner-and-automation) | tools | M | 6 or 8 |
| [Profiling](#profiling) | tools | L | 6; GPU 7 |
| [Plugins and extensions](#plugins-and-extensions) | tools | M | 8 |
| [Project-less editor](#project-less-editor) | editor | S | decision before 6 |
| [Networking](#networking) | later | XL | after V0.1 |
| [Scripting](#scripting) | gameplay | S + M | fast restart 6; Lua after V0.1 |
