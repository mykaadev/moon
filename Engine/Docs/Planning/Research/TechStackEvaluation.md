# Tech Stack Evaluation

Every area of Moon's stack, weighed with the same questions: does it fit a game engine and its tools, how fast is it, how big is it (and is it a single file), is its license on the [allowed list](../../Reference/Licenses.md#licenses-that-may-come-in), is it maintained, and how much work would Moon's own version be. The answer for each area is one of: **keep** (in use, stays), **use** (a large, hard library comes in when its work starts), **own** (Moon writes its own, with open libraries as models and no code copied), or **later**. The [principles](FeatureCatalogue.md#principles) decide close calls: keep it simple, one choice per area, small libraries are models.

Facts (versions, dates, licenses, sizes) were checked on 2026-12-01 against each project's repository and documentation. The [Feature Catalogue](FeatureCatalogue.md) follows these decisions; the [Stack status](../StackStatus.md) tracks what is built.

## Contents

- [Decisions](#decisions)
- [Decided](#decided)
- [Game UI](#game-ui)
- [Rendering](#rendering)
- [Runtime systems](#runtime-systems)
- [Tools and pipeline](#tools-and-pipeline)

## Decisions

| Area | Decision | Choice |
| --- | --- | --- |
| UI, for tools and games | keep, and own | **one UI library: Dear ImGui, under Moon's own UI layer (`SUI`)**. The layer grows what games need: anchored layout (Clay as the model), style assets, tweens, gamepad focus and widget assets saved as data and drawn each frame, so a designer can edit them. *Decided; differs from the research below* |
| GPU API | use | SDL_GPU, already part of SDL3 |
| Shaders | use | Slang, offline only (`slangc` at build and cook time); hot reload runs it as a child process |
| 2D rendering | keep, then own | SDL_Renderer now, with sorting and batching; in step 7, SDL_Renderer on the GPU device as a bridge, then Moon's own sprite pass |
| Images | keep, then own | `SDL_LoadPNG` (stb_image inside SDL) for source images; in step 8, Moon's own BC encoders in KTX2 (models: stb_dxt, bc7enc). Basis Universal only for a mobile or web target |
| Text | keep, then use | stb_truetype reads fonts; msdfgen's core builds MSDF atlases at cook time. No FreeType (its license is not on the list) |
| Mesh import | own, and use | Moon's own glTF reader (models: cgltf, jsmn); meshoptimizer for optimization, LODs and clusters. *Changed from "fastgltf: use"* |
| Modern rendering | own | the simplest version of each: frustum culling, PBR, cascaded shadows, post-processing and a tiny render graph in step 7; LOD late in 7; clustered lighting when needed; Hi-Z and cluster geometry after V0.1 |
| ECS storage | keep, then own | EnTT now; Moon's own sparse-set storage (EnTT as the model) after V0.1 |
| TOML | keep, then own | toml++ reads; every file is written by Moon's own `FTomlWriter` (done); Moon's own reader later, checked with toml-test |
| JSON | own | `FJsonWriter` (done: the CLI's results; next the test reporter and trace export), a reader with the MCP adapter |
| 2D physics | keep | Box2D |
| 3D physics | use | Box3D; Jolt if Box3D is still alpha when step 7 starts |
| Audio | keep, own, use | SDL3 streams and Moon's mixer, grown with miniaudio as the model; stb_vorbis for Ogg Vorbis, the one compressed format. *Changed from "dr_libs: use"* |
| Tweens | own | models with open code: tweeny, LitMotion. PrimeTween and DOTween only by their docs and behaviour, because their licenses do not allow reading their code |
| Flipbooks and skeletal animation | own | flipbooks in step 4; skeletal after step 7, with ozz-animation as the model |
| Navigation and AI | own, and use | grid A*, state machines and later behaviour trees are Moon's own; Recast and Detour for navmeshes, fetching only their folders |
| Scripting | keep, then use | gameplay in C++, rebuilt and followed by a fast restart that reopens the same scene; no live C++ reload. Lua 5.5 later, with reloading of scripts and bindings from reflection. *Decided* |
| Networking | later | ENet. *Changed from GameNetworkingSockets* |
| Jobs | later | Moon's own small job system, enkiTS as the model |
| Platform | keep | SDL3; its dialogs, processes, async IO, storage, locale and checksums come before any library |
| Tests | keep | doctest (tests only, never shipped), with a Moon JSON reporter for the test panel |
| Profiling | own | Insights, with Tracy as the model; `.mtrace` files and Chrome trace export next |
| File watching | own | polling first, then inotify and ReadDirectoryChangesW; dmon as the model |
| Node graphs, plots and curves | own | one node-graph widget (models: imnodes, imgui-node-editor) and one graph widget (models: ImPlot, ImCurveEdit) |
| Packaging | own | a simple `.mpak` archive, uncompressed at first; a 64-bit hash modelled on XXH64 |
| Crashes, logs, localization, MCP | own | all small; ICU, Crashpad and HarfBuzz stay out until a game needs them |
| Build and Windows | keep | CMake, Ninja, ccache, mold. Windows builds use GCC 16 with MinGW-w64, the only compiler with C++26 reflection, until Microsoft's compiler supports it. *Decided* |

## Decided

1. **One UI library.** Dear ImGui under Moon's own `SUI` layer serves tools and games. One library is simpler to learn and to read than two, and many people know Dear ImGui already. What Dear ImGui lacks for players (anchors, animation, artist styling, game-like gamepad focus, a designer) belongs in Moon's layer: it lays widgets out with Clay's sizing rules as the model, applies style assets, lets tweens change widget values before they are drawn, adds a focus and back stack on top of Dear ImGui's navigation, and reads widget assets (data) each frame, so the editor can edit screens as data. The limits are known: very rich UI (large drag-and-drop inventories, long lists, right-to-left text) would stretch it, Dear ImGui ships inside games, and the layer decides what input Dear ImGui sees during play. Clay stays a model, not a dependency; microui is too small to build on. The [Game UI](#game-ui) research below recommended a separate retained widget layer; it is kept for its findings on layout, focus, text and the designer, which apply to the layer as decided.
2. **No live C++ reload.** C++ compiles to machine code at fixed addresses, and a running program is full of pointers into that code: the virtual function tables of objects, callbacks, functions copied into their callers. Replacing the code means finding and fixing every such pointer, and rebuilding every object whose class changed shape, or the program crashes later in an unrelated place. Moon also links game code into one executable, so there is nothing separate to swap. Commercial tools manage function bodies only, with deep compiler and linker work. Lua has none of these problems: a script is data that the Lua VM runs, so reloading it means running the new script. So C++ changes mean a rebuild and a fast restart that reopens the same scene, and Lua, when it comes, reloads its scripts.
3. **Windows on GCC.** Only GCC 16 has C++26 reflection, which `MPROPERTY` needs. On Windows, Moon builds with GCC through MinGW-w64 and makes normal Windows programs. Debugging there uses gdb or lldb (for example in VS Code), since Visual Studio's debugger cannot read GCC's debug information. When Microsoft's compiler or Clang gains reflection, Moon can move to it.

## Game UI

> **Decided differently:** tools and games share Dear ImGui under Moon's own layer ([Decided](#decided), point 1). This research is kept for its findings on layout, focus, text, tweens and the designer, which the layer uses.

Game UI covers what players see: menus, the HUD, settings and dialogs. It must work with a gamepad and a mouse. It must scale to any resolution, animate with the tween library, take an artist's style, and be designed in an editor. Tools UI is what developers see: the editor, the Launcher, Insights and debug panels.

Moon has one UI layer today: `SUI` widgets and `FUIStyle` tokens on Dear ImGui. Tools use it. Moon Miner's HUD does not: `MMoonMinerGame::DrawHud` draws text and bars with `MRenderer::DrawText` at pixel positions in C++. That code has hard-coded colors, a 20 px margin, a blink done by hand, and no focus or gamepad menus.

This page compares the options and recommends one for game UI and one for tools. Facts were checked on 2026-12-01 against GitHub and each project's docs.

### Options

| Option | What it is | Size | License | Fit for game UI | Fit for tools | Effort for Moon |
| --- | --- | --- | --- | --- | --- | --- |
| Dear ImGui (in use) | immediate-mode widgets for tools | ~59k lines in 6 core files, 1.93.1 (Nov 2026) | MIT | poor | excellent | none (built) |
| Clay | immediate-mode layout only, renderer-agnostic | 1 header, 5,058 lines | zlib | layout only | no | model: S |
| Own retained tree (Slate/UMG style) | widgets as objects, slots, layout, focus, binding, assets | to write: ~8-12k lines first | Moon (MIT) | excellent | not needed | L runtime, L designer |
| RmlUi | HTML/CSS-like documents, DOM, data binding | ~3.4 MB source, C++17, FreeType | MIT | good | fair | use: M, but a second "language" |
| Nuklear | immediate-mode widgets, single header | 31,772 lines | MIT or public domain | poor | fair | none worth it |
| microui | tiny immediate-mode widgets | 1,208 lines C | MIT | poor | toy | none |
| Yoga | flexbox layout engine (React Native, Unity UI Toolkit) | ~417 KB C++ core | MIT | layout only | no | model: reference |
| NoesisGUI | XAML game UI middleware | large | proprietary, paid | n/a | n/a | **not allowed** |

### Dear ImGui for game UI

Its own FAQ says it plainly: "Dear ImGui is NOT designed to create a user interface for games" ([FAQ](https://github.com/ocornut/imgui/blob/master/docs/FAQ.md)). Its [list of software](https://github.com/ocornut/imgui/wiki/Software-using-dear-imgui) has many games, but none is documented as using it for player menus or HUDs. Engines such as [O3DE](https://docs.o3de.org/docs/user-guide/gems/reference/debug/imgui/) and [Dagor](https://gaijinentertainment.github.io/DagorEngine/dagor-tools/dear-imgui/dear_imgui.html) keep it for debug and non-release builds.

Strengths:
- Fast, mature and very active (1.93.1, released 2026-11-26). Since 1.92, fonts work at any size without baking glyph ranges in advance.
- Gamepad and keyboard navigation exist (`ImGuiConfigFlags_NavEnableGamepad`), with directional scoring between widgets.
- Moon already has it, wrapped, in every program.

Limits for players:
- **Styling.** One global style of flat colors, padding and rounding. The FAQ calls skinning "somewhat" possible. Nine-slice art, textured buttons, gradients and per-screen themes all need custom drawing.
- **Animation.** No animation model. No render transform (scale, rotation) on a widget, no opacity per widget, no enter or exit transitions. Each tween would be hand-written per widget.
- **Layout.** A cursor that flows down the window. No anchors to screen corners, no fit or grow sizing, no aspect boxes. Centering needs measuring by hand. Style sizes do not rescale cleanly at run time; the FAQ calls style scaling "massively work in progress".
- **Retained state.** None by design. The UI is code, so there is nothing for a designer to save and nothing for an artist to edit.
- **Focus look.** Navigation is made for tools: a rectangle highlight, no focus scopes per screen, no "back" stack, no per-device button glyphs.
- **Text.** Bitmap glyphs, no text shaping, no right-to-left text.
- **Input.** It wants to own keyboard and gamepad input (`WantCaptureKeyboard`). The game's input actions would have to fight it.

Verdict: keep it for tools, never for players.

### Clay

[nicbarker/clay](https://github.com/nicbarker/clay): "C Layout". A single C99 header that also compiles as C++20. zlib license, ~18.5k stars. The last release is v0.14 (2025-06-06); the main branch is active (last push 2026-05-20) and has features newer than the release. It is pre-1.0, and the API still changes.

What it is:
- **Layout only.** You declare a tree of elements each frame with macros (`CLAY({ .layout = ... }) { children }`). It returns a sorted list of render commands: rectangles, borders, text, images, scissor clips and custom elements. Any renderer draws them.
- **Sizing** per axis: fixed, fit to content, grow to fill, percent of parent, with min and max. Padding, child gap, child alignment, aspect ratio, scroll containers. **Floating elements** attach to the parent, the root or any element by id, at one of nine attach points. These are close to UMG anchors.
- **Text** goes through a measure-text callback that the program supplies. Clay wraps text and caches the measurements per word. The README warns that a slow measure function dominates the cost.
- **Performance:** "microsecond layout" (no published benchmark), static arena memory, no malloc, about 3.5 MB for 8,192 elements.
- **Pointer:** the program passes the mouse position; Clay answers "is this element hovered".
- **Transitions** (main branch only): animate position, size and colors with an easing function and enter and exit states. They need stable element ids.

Gaps: no keyboard or gamepad focus, no text input, no widgets (a button is a rectangle plus a hover test), no styles or themes, no data binding, no saved assets. The tree is rebuilt in code each frame, so a designer cannot edit it.

Verdict: an excellent **model** for the layout pass. At 5k lines it is "small" under Moon's principles, and its macro C API does not fit Moon's style. Read it; do not use it.

### Moon's own retained widget tree

This is the Slate and UMG shape. Widgets are objects that live between frames. Panels hold children in **slots**, and a slot carries the layout data (anchors, padding, alignment, fill). A layout pass runs only when something marks the tree dirty (invalidation). A paint pass makes draw commands. Widget properties are reflected (`MPROPERTY`), so the Details view, the designer, data binding, saving and the tween library all reach them by path. A widget asset saves the tree as data. This matches what Unreal users expect ([UMG](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-ui-designer-quick-start-guide-in-unreal-engine), [Common UI](https://dev.epicgames.com/documentation/en-us/unreal-engine/common-ui-plugin-for-advanced-user-interfaces-in-unreal-engine)). Godot's [Control and Container](https://docs.godotengine.org/en/stable/tutorials/ui/size_and_anchors.html) model is the same idea with readable MIT code.

Pros: designer-friendly, artist-styled, tween-friendly, gamepad focus is natural (focus is a property of a living object), hot reload of assets, cheap per frame (layout cached). One reflection system drives everything. No foreign language (HTML, CSS, XAML).

Cons: Moon writes and maintains it. Text input, rich text and scroll lists take real work. It is a second UI system beside `SUI`, so the scopes must stay clear: `SUI` for tools, the widget tree for players.

#### Minimum viable version

- **Panels (4):** `SCanvasPanel` (anchors, offsets, alignment: the HUD corners); `SStackBox` (vertical or horizontal, with Clay's fixed, fit, grow and percent sizing, padding and gap); `SOverlay` (children on top of each other); `SSafeZone` (keeps children inside the TV-safe area).
- **Leaves (5):** `STextBlock`, `SImage` (with nine-slice), `SProgressBar`, `SButton`, `SSpacer`.
- **Every widget:** visibility, opacity, tint, and a **render transform** (translation, scale, angle, pivot) that changes how it draws but not the layout. Tweens animate these without a relayout.
- **Scaling:** design at 1920x1080. A DPI scale from the shortest screen side, as UMG's scale rule does. Anchors keep the corners right on any aspect ratio.
- **Binding:** a widget property binds to a reflected path on a source object (`Run.CarriedOre`). Read once per frame, compare, and mark dirty only on change. No event system at first.
- **Screens:** a world-scoped `MGameUISubsystem` owns layers (HUD, Menu, Modal) and a stack per layer. The top screen gets focus and the "back" action. This is Common UI's activatable stack, simplified.

Rough size: layout ~1.5k lines, widgets ~2.5k, focus and navigation ~1k, binding ~0.5k, asset load and save ~1k, tests.

### The others, briefly

- **[RmlUi](https://github.com/mikke89/RmlUi)** (MIT, 6.3 released 2026-08-22, active): the strongest ready-made option. It has flexbox, CSS transitions and animations, data binding, gamepad-capable focus, and a debugger. But it is large (~3.4 MB of source, C++17), needs FreeType or a custom font engine, and brings HTML and CSS as a second authoring language. Its DOM does not use Moon's reflection, so the Details view, tweens by path and the designer would all need bridges. It breaks "one way to do each thing" and does not feel like UMG.
- **[Nuklear](https://github.com/Immediate-Mode-UI/Nuklear)** (MIT or public domain, v4.13.4, active): immediate mode, like ImGui but less capable. It has the same limits for players and adds nothing for tools.
- **[microui](https://github.com/rxi/microui)** (MIT, 1.2k lines, no push since 2024-08): a teaching-sized immediate-mode UI. Useful only to read.
- **[Yoga](https://github.com/facebook/yoga)** (MIT, v3.2.1, active): a full CSS flexbox engine, used by React Native and as the layout core of Unity's [UI Toolkit](https://docs.unity3d.com/Manual/UIElements.html). Too big for Moon's needs. Its docs are a good reference for the exact flexbox rules if Moon's layout grows.
- **Unity UI Toolkit:** retained tree, UXML for structure, USS for style, a UI Builder designer, Yoga layout. It confirms that the retained tree with a designer is the industry shape. Only its public docs and behaviour may be studied.
- **Godot Control/Container:** anchors and offsets on every control, and containers that place their children. MIT, so its code may be read as a model.
- **[NoesisGUI](https://www.noesisengine.com/licensing.php):** proprietary and paid (Indie from €195 per project, Pro from €9,000). Not allowed under Moon's license rules ([Licenses](../../Reference/Licenses.md)).

### The designer

The designer is a tool, so it is built with `SUI` on ImGui. It **hosts** the runtime widget tree, as UMG's designer hosts real widgets inside the editor:

- **Designer canvas:** the runtime tree draws into a render target shown in a panel, the same way the viewport works. On top: selection boxes, resize handles, the anchor gizmo (a flower at the anchor point), and snapping. A bar picks a preview resolution (720p, 1080p, 1440p, 4K, 4:3, 21:9, Steam Deck), the DPI scale and the safe zone.
- **Palette** of widget classes, dragged onto the canvas or the hierarchy.
- **Hierarchy:** the widget tree in the outliner's striped tree view.
- **Details:** the reflection Details view, with slot properties first, then the widget's own.
- **Animations:** tracks on widget property paths, edited in the tween library's timeline and curve editor.
- **Bindings:** pick a source class and a property path, checked against reflection.
- Every edit is a command, so undo and agents work. Saving hot-reloads the widget in a running game.

**Asset format:** TOML, like scenes and prefabs, and laid out like them: `HUD.widget` names the root and the format version, and `Objects/<guid>.toml` holds one widget each, with its class, parent, slot and properties. One file per widget keeps merges clean. A widget asset can place another widget asset as a child, as prefabs nest. A `.uistyle` asset holds an artist's named styles (fonts, colors, brushes, nine-slice margins, focus look). Widgets refer to styles by name, so a reskin touches no widget file.

### Focus, text and tweens

**Gamepad focus.** Focus is a pointer to one widget. Navigation uses three input actions in a `UI` context of the `.input` file: `Navigate` (D-pad and left stick, with repeat while held), `Accept` and `Back`. These are ordinary input actions, so they rebind like any other. To pick the next widget in a direction, score the focusable widgets inside the current screen by distance and overlap; Dear ImGui's nav scoring (MIT) is the model. Each widget can override per direction: escape, stop, wrap, or an explicit widget. The mouse and the gamepad share focus. The focus ring shows only after the last input came from a gamepad or keyboard. Button prompts take glyphs from the device in use and the current binding.

**Text.** Short term, keep stb_truetype bitmap atlases (already in use), and bake each font at the size after DPI scale, again when the scale changes. This is crisp at every resolution as long as text is not scaled by tweens. Next, **MSDF**: [msdfgen](https://github.com/Chlumsky/msdfgen) (MIT, v1.13.1, 2026-11-11). Use its dependency-free core only (~258 KB, 63 files); its extensions pull in FreeType, TinyXML2 and libpng. The algorithm (edge coloring, error correction) is hard, so it is used rather than modelled, as the catalogue already says. Moon packs its own atlas; [msdf-atlas-gen](https://github.com/Chlumsky/msdf-atlas-gen) (MIT) is the model. MSDF needs a small fragment shader (median of three channels). That comes with SDL_GPU, or sooner through SDL 3.4's [custom GPU render state](https://wiki.libsdl.org/SDL3/SDL_CreateGPURenderState) on the 2D renderer. MSDF keeps text sharp under scale tweens and at 4K from one atlas. HarfBuzz stays for later, for scripts that need shaping.

**Tweens.** The tween library already plans to tween reflected properties by path, so it reaches widgets with no glue: `Score.RenderTransform.Scale`, `OxygenBar.Tint`, `Menu.Opacity`. A widget animation asset is a timeline of such tracks, and `PlayAnimation("Pulse")` runs it through the tween subsystem. UI tweens run on unscaled time, so a pause menu animates while the game is paused. Render-transform, opacity and tint tracks never cause a relayout. Tweens of layout values (a slot's padding, a panel's size) mark the widget dirty. Screen push and pop get enter and exit animations, as Clay's transitions do.

### Recommendation

**Game UI: Moon's own retained widget tree, Slate and UMG in shape, with Clay as the model for layout.** No game UI library is used directly. msdfgen's core comes in later for text.

**Editor and tools: stay on Dear ImGui long term, behind `SUI`.** It is the best tool for tools, it is very active, and Moon has already built docking, layouts and the style on it. The rule that no ImGui type appears in public headers keeps the door open. The designer is a tools panel on `SUI` that hosts the runtime tree in a render target.

Architecture:
- **`UI` module (exists):** `SUI` on ImGui, tools only. Unchanged.
- **New `GameUI` runtime module** above `Engine`. It holds the widgets (`SWidget` and the classes above), `MWidgetTree` (one loaded widget asset: layout, focus, bindings), `MGameUISubsystem` (layers and screen stacks), and `F` libraries of static functions for layout, navigation and binding.
- **Written as Moon's own, from models:** layout (Clay; Yoga's docs for flexbox rules; Godot's anchors), directional navigation (Dear ImGui's nav scoring), screen stacks and the DPI scale rule (Common UI and UMG public docs and behaviour only), atlas packing (msdf-atlas-gen).
- **Used:** stb_truetype (now), msdfgen core (with the shader step), the tween library, input actions, reflection, the asset system.
- Drawing goes through `MRenderer` (rectangles, nine-slice images, text) in a pass after the world, so the game UI shares the game's renderer and fonts and needs no ImGui in shipped builds.
- The catalogue line "Game UI is built on Moon's own UI layer" should then read: game UI is Moon's own retained widget layer, and tools use `SUI` on Dear ImGui.

#### First milestone: Moon Miner's HUD as data

1. `GameUI` module with `SCanvasPanel`, `SStackBox`, `SOverlay`, `STextBlock`, `SImage`, `SProgressBar` and `SButton`. Two-pass layout (measure, then arrange), with fixed, fit, grow and percent sizing, anchors and the DPI scale rule. Tests for layout at 720p, 1080p, 4K and 21:9.
2. `HUD.widget` written by hand in TOML: OXYGEN label and bar top-left, ORE below, SCORE and TIME top-right, the message bottom-center. Colors come from a `MoonMiner.uistyle`.
3. Bindings to the run's reflected values replace the `FString::Format` calls. The low-oxygen blink and the ORE pulse on banking become two tweens on render transform and tint.
4. Title and game-over screens as widget assets with `SButton`s, gamepad and keyboard focus, and `Accept` and `Back` from a `UI` input context.
5. Hot reload: editing `HUD.widget` or the style updates the running game. `DrawHud` and its color constants are deleted.

No designer in this milestone. The Details view edits widget properties, and the designer follows in step 6.

#### What would change this decision

- **Rich or complex game UI becomes the main need** (MMO inventories, long scrolling lists, rich text, many languages with shaping): RmlUi becomes worth its size.
- **Clay reaches 1.0 with a stable, C++-friendly API**: re-check, but keep it as a model unless the layout pass becomes a real maintenance cost.
- **The editor must run user-made widgets** (editor utility widgets made in the designer), or ImGui's docking branch stalls: move tools onto the widget tree, one panel at a time, behind `SUI`'s API.
- **Accessibility or IME text input in tools becomes a requirement**: ImGui is weak there, and that would also push tools toward the widget tree.
- **The renderer moves to SDL_GPU sooner than planned**: start with MSDF text at once and skip the per-size bitmap atlases.

## Rendering

Scope: the GPU layer, shaders, 2D, images, text, mesh import, and the modern rendering features Moon may grow into. Facts checked on 2026-12-01 against the GitHub API, release archives and project pages. Sizes are source lines unless noted.

Today: 2D on SDL_Renderer (`MRenderer.cpp`, about 400 lines: rects, lines, `SDL_RenderGeometry` quads), ImGui on `imgui_impl_sdlrenderer3`, PNG through `SDL_LoadPNG`, glyph atlas through stb_truetype. Planned: own 3D renderer on SDL_GPU, Slang shaders.



### 1. GPU API layer

| Option | What it is | Size / files | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| **SDL_GPU** (SDL 3.4.22, 2026-12-01) | Thin modern API over Vulkan, D3D12, Metal. Compute, indirect draws, storage buffers, 2D arrays, cubes, mip generation, debug labels. Automatic barriers. | Part of SDL3, already linked | zlib | Best. No new dependency. Same device can back SDL's 2D renderer and ImGui. | Low to start |
| sokol_gfx | Single-header API: GL, GLES3, D3D11, Metal, WebGPU, and a new Vulkan backend. No D3D12. | 1 file, 31,000 lines | zlib | Good, but duplicates SDL; needs its own shader tool (sokol-shdc, built on glslang + SPIRV-Cross + Tint). | Medium |
| bgfx | Large multi-backend renderer with its own shader dialect and `shaderc`. | Large repo + `bx` + `bimg` | BSD 2-clause | Poor: its own shader language and build fight Slang and CMake. | Medium-high |
| Diligent Engine | Full C++ RHI (D3D11/12, Vulkan, GL, Metal, WebGPU), HLSL. | Very large, many submodules | Apache 2.0 | Poor: a second engine-sized framework. Last tagged release v2.5.6 (2024-09). | High |
| Raw Vulkan (+ D3D12 + Metal later) | Write each backend yourself. | Moon's own; thousands of lines per backend | n/a | Poor for a small team: three backends, sync, memory. | Very high |

SDL_GPU limits (from `SDL_gpu.h` at 3.4.22 and the SDL wiki FAQ): no mesh shaders, no ray tracing, no bindless resource arrays, no occlusion or timestamp queries, no GPU-written draw count (`draw_count` is a CPU value), one queue (no async compute). `first_instance` in indirect draws needs an opt-in feature and does not feed `SV_InstanceID`.

How SDL_GPU takes shaders: the app says at device creation which formats it can supply, and SDL picks a backend. Formats: `SPIRV` (Vulkan), `DXBC` SM 5.1 or `DXIL` SM 6.0 (D3D12), `MSL` source or `METALLIB` (Metal). Resources must follow fixed rules per stage. Vulkan: vertex set 0 = textures/storage, set 1 = uniforms; fragment sets 2 and 3. D3D12: the same split in `space0..3` with `t`, `s`, `b` registers. Metal: flat argument tables from 0, vertex buffers start at `[[buffer(14)]]`. SDL offers SDL_shadercross for runtime cross-compiling; Moon does not need it with Slang. Sources: [SDL3 GPU wiki](https://wiki.libsdl.org/SDL3/CategoryGPU), [SDL_CreateGPUShader](https://wiki.libsdl.org/SDL3/SDL_CreateGPUShader), [why shaders work this way](https://moonside.games/posts/layers-all-the-way-down/), [SDL_gpu_examples](https://github.com/TheSpydog/SDL_gpu_examples) (zlib).

**RECOMMENDATION: use SDL_GPU.** It is already in the build, zlib, active, and covers Linux, Windows and macOS with one API. Its missing features (mesh shaders, bindless, queries) only matter for advanced GPU-driven work, and the simplified designs in section 7 avoid them. sokol_gfx is the only close rival, and it would add a second platform layer and a second shader tool.

**What would change this:** a need for mesh shaders, ray tracing or bindless textures that SDL_GPU still lacks when Moon gets there; or a web target (SDL_GPU has no WebGPU backend today, sokol_gfx does).


### 2. Shaders

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| **Slang** (v2026.23, 2026-11-26) | HLSL-like language with modules, generics, reflection. One compiler emits SPIR-V (directly), HLSL, DXIL, MSL, GLSL. | Linux x86_64 release: 30 MB archive, 106 MB unpacked; `libslang-compiler.so` 36 MB, `libslang-glslang.so` 10 MB, standard modules about 40 MB | Apache 2.0 with LLVM exception | Best: one tool for every SDL_GPU backend, plus reflection to fill `SDL_GPUShaderCreateInfo` counts. | Medium |
| HLSL + DXC | Microsoft's compiler: DXIL and SPIR-V (`-spirv`). | Large; Linux binaries exist | NCSA + Apache 2.0 with LLVM exception | Metal needs SPIRV-Cross on top (that is what SDL_shadercross does). Two tools. | Medium |
| GLSL + glslang | Khronos reference compiler: SPIR-V only. | Large | BSD 3, MIT, Apache 2.0 (+ GPL-3 with Bison exception text) | Needs SPIRV-Cross for HLSL and MSL. Weakest language for modules. | Medium |

Offline use: yes. `slangc` runs at build or cook time and writes blobs; no game links Slang, so no Slang code or license ships in a game. Slang can also write precompiled `.slang-module` IR files to speed up builds.

Bundled third parties (from the release's `third-party-notices/` and `LICENSES/`): glslang (BSD 3, MIT, Apache 2.0, and a GPL-3 text with the Bison exception for its historical parser skeleton; the exception allows any terms), SPIRV-Tools (Apache 2.0), miniz (MIT), lz4 (BSD 2), unordered_dense (MIT); the license folder also carries NCSA (LLVM), Boost, Unlicense and CC BY 4.0 texts. Source tree also vendors lua, imgui, glm, cmark, mimalloc, fast_float and more for its tools; none reach Moon when only the release binary is used.

Downstream tools: SPIR-V and MSL are made by Slang itself. DXIL goes through DXC's `dxcompiler` library at compile time (NCSA license, not on Moon's list; build-time only). DXBC needs Windows `fxc`. `metallib` needs Apple's toolchain; SDL_GPU accepts MSL source, so Moon can skip it.

Hot reload options: (a) the editor watches `.slang` files and runs `slangc` as a child process (`SDL_CreateProcess`, already used), then rebuilds the pipelines that use it; (b) link `libslang` into the editor only and compile in process. Option (a) keeps the 36 MB library out of every program and crashes in the compiler cannot take the editor down.

Risks to flag:
- Binding layout must match SDL_GPU's set/space rules on every backend. Pin each resource with explicit `register(..., spaceN)` and `[[vk::binding(n, set)]]`, and test Metal output early; Slang's Metal path is younger than its SPIR-V and HLSL paths.
- Fast release cadence (monthly tags): pin one version and its hash, as SDL is pinned.
- Windows D3D12 needs DXC's library beside `slangc` on the build machine. Vulkan on Windows needs nothing extra.
- Size of the toolchain download (30 MB) for every developer machine; fetch the release archive, not the repository (276 MB repo with many submodules).

**RECOMMENDATION: use Slang, offline only, via `slangc`.** The decision holds. It is the only option that reaches all three SDL_GPU formats with one tool and gives reflection. Ship compiled blobs per backend in cooked data; in the editor, recompile on file change through a child process.

**What would change this:** Slang's Metal output failing SDL_GPU's binding rules in practice (then emit SPIR-V and add SPIRV-Cross for Metal only); or Slang dropping Linux release binaries.


### 3. 2D rendering

| Option | What it is | Fit | Effort |
| --- | --- | --- | --- |
| **Keep SDL_Renderer** | Today's path. `SDL_RenderGeometry` already batches; SDL 3.4 adds `SDL_SCALEMODE_PIXELART`, wrap addressing. | Fine for Moon Miner now. No custom shaders, no lights, no depth. | None |
| SDL_Renderer on the GPU device | SDL 3.4: `SDL_CreateGPURenderer` builds the 2D renderer on an SDL_GPU device; `SDL_CreateGPURenderState` adds custom fragment shaders; textures can wrap GPU textures (`SDL_PROP_TEXTURE_CREATE_GPU_TEXTURE_POINTER`). | A bridge: 2D and ImGui keep working while 3D passes are added on the same device. | Low |
| Own 2D pass on SDL_GPU | Sprites as instanced quads from a storage buffer, sorted by view depth then sorting layer, one draw per texture/material run. | The end state: lights, normal maps, MSDF text, post-processing, same camera as 3D. ImGui moves to `imgui_impl_sdlgpu3`. | Medium |

**RECOMMENDATION: keep SDL_Renderer now; switch in step 7 in two moves.** First, create the SDL_GPU device and run SDL_Renderer on it through `SDL_CreateGPURenderer`, so nothing breaks while the 3D renderer grows. Second, replace the 2D path with Moon's own sprite pass on SDL_GPU when the first feature needs a shader: 2D lights, MSDF text or bloom. Do sorting and batching now in front of SDL_Renderer (sort keys, merge runs by texture); that code carries over unchanged.

**What would change this:** a near-term need for 2D lights in Moon Miner (then move to the own pass earlier); performance problems with many sprites on SDL_Renderer.


### 4. Images and textures

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| **SDL_LoadPNG** (in use) | SDL 3.4's PNG and JPEG loader. It is stb_image 2.30 inside SDL (`src/video/SDL_stb.c`, `STBI_ONLY_PNG`, `STBI_ONLY_JPEG`); saving uses miniz. | In SDL | zlib (SDL), stb_image PD/MIT, miniz MIT | Good for source import. | None |
| stb_image direct | Same decoder, more formats (TGA, BMP, HDR, PSD). | 1 file, 7,800 lines | PD or MIT | Redundant: SDL already carries it. | Low |
| Own PNG reader | Needs inflate plus PNG filters. | ~1,500 lines | own | No gain over the copy inside SDL. | Medium |
| QOI | Simple lossless format, fast. | 1 file, 650 lines | MIT | Not needed: cooked data should be GPU formats, not another lossless format. | Low |
| Basis Universal (v2.50, 2026-08) | Supercompressed textures that transcode at load to BC, ASTC, ETC. | Transcoder: one 1.7 MB `.cpp` plus ~1.7 MB of tables, plus a zstd decoder (0.9 MB) for KTX2 | Apache 2.0; zstd BSD (dual BSD/GPL-2, take BSD) | Strong for mobile and web; overkill for desktop only. | Medium |
| BC formats direct + KTX2 container | Cook to BC7 (color), BC5 (normals), BC4 (masks), with mips, in a KTX2 file Moon reads itself. | KTX2 header: a few hundred lines. Models: stb_dxt (720 lines, PD/MIT) for BC1-5, bc7enc (`bc7enc.cpp` ~2,500 lines, MIT or Unlicense) for BC7. | own | Best for Linux, Windows and Apple-silicon Macs, which all sample BC. | Medium |

License note: SDL 3.4 now bundles stb_image and miniz. Their license texts are now shipped with the other parts SDL bundles ([Licenses](../../Reference/Licenses.md#what-the-engine-ships)).

**RECOMMENDATION: keep `SDL_LoadPNG` for source images; later (step 8, cooking) write Moon's own BC encoders from the stb_dxt and bc7enc models and store them in KTX2, read by Moon.** Desktop GPUs all read BC, so a runtime transcoder adds 3+ MB of code for no gain. Start BC7 with a single mode (mode 6) and grow only if quality needs it.

**What would change this:** a mobile, web or console target (then use Basis Universal, encoder at cook time and transcoder at load); very large texture sets where cook time matters (then use bc7enc_rdo or ISPCTextureCompressor, MIT, as a library).


### 5. Text

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| **stb_truetype** (in use) | TrueType parser and rasterizer; also single-channel SDF (`stbtt_GetCodepointSDF`) and raw outlines (`stbtt_GetGlyphShape`). | 1 file, 5,300 lines | PD or MIT | Good reader. Bitmaps blur when scaled; single SDF rounds corners. | None |
| msdfgen core (v1.13.1, 2026-11) | Multi-channel SDF: sharp corners at any scale; median-of-3 in the shader. | Core: 6,700 lines C++, no dependencies | MIT | Good, at cook time only. Its "ext" module pulls FreeType, TinyXML2, libpng: skip it. msdf-atlas-gen (MIT) is a model for atlas packing. | Low-medium |
| FreeType | Full font engine with hinting. | Large | FTL (BSD-like, credit required in docs) **or** GPL 2 | Flag: FTL is not on Moon's allowed list and asks for a credit line; GPL is forbidden. Not needed. | Medium |

**RECOMMENDATION: keep stb_truetype as the font reader; build MSDF atlases at import/cook time with msdfgen core, fed with outlines from stb_truetype.** Runtime cost is one small shader. Until the 2D path has shaders, keep today's bitmap atlas. msdfgen core is used as a library (not a model) because its edge colouring and error correction are the hard part. stb_truetype stays a model candidate: Moon may later write its own TrueType reader from it.

**What would change this:** right-to-left or complex scripts (add HarfBuzz for shaping; still no FreeType); hinted small UI text at exact pixel sizes (ImGui keeps its own path).


### 6. Mesh import

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| fastgltf (v1.0.2, 2026-11) | Fast C++ glTF 2.0 parser on simdjson. | ~15,000 lines + simdjson (v5.3.0, large amalgamated files) | MIT + Apache 2.0 (simdjson) | Speed Moon does not need: import runs in the editor, not in games. Two libraries for one job. | Low |
| cgltf (v1.15, 2025-02) | Single-file C glTF loader; embeds jsmn (MIT) for JSON. | 1 file, 7,200 lines | MIT | Good model: plain, complete, easy to read. Quiet since early 2026. | Low as library |
| **Own glTF reader modelled on cgltf** | Reads `.gltf`/`.glb`: buffers, accessors, meshes, metallic-roughness materials, textures, nodes; skins and animation later. Own small JSON reader, modelled on jsmn (~500 lines, MIT). | ~2,000-3,000 lines | own | Fits the principles: small library, so a model. Engine-owned types end to end. | Medium |
| meshoptimizer (v1.3, 2026-09) | Vertex cache and fetch order, simplification, meshlets, cluster partitioning. | ~17,000 lines in `src/` | MIT | Large and hard: use as a library, at import/cook only. | Low |

**RECOMMENDATION: write Moon's own glTF reader from the cgltf model; use meshoptimizer directly.** glTF is a well-specified JSON format, and the import path runs only in the editor, so parse speed is irrelevant. This changes the catalogue's current plan ("fastgltf: use") and removes simdjson. meshoptimizer is exactly the "large, hard library" the principles allow: run vertex-cache and fetch optimisation on every imported mesh, `meshopt_simplify` for LODs, `meshopt_buildMeshlets` for clusters.

**What would change this:** needing many glTF extensions (Draco, KTX2 textures inside glTF, meshopt compression) or very large scenes where import time hurts; then fastgltf.


### 7. Modern features, as models only

All are written by Moon from public papers and talks. Steps refer to the roadmap.

| Feature | Simplest version worth doing | When | Key references |
| --- | --- | --- | --- |
| Frustum culling | CPU test of bounding spheres (then boxes) against 6 planes taken from the view-projection matrix. Same code per shadow cascade; a rect test for 2D. | Step 7 | [Fast Extraction of Viewing Frustum Planes](https://www.gamedevs.org/uploads/fast-extraction-viewing-frustum-planes-from-world-view-projection-matrix.pdf) |
| Occlusion culling (Hi-Z) | Two passes: draw what was visible last frame, build a depth pyramid in compute, test the rest against it, draw the newly visible. Needs instance data on the GPU. | After V0.1 | [Hi-Z map occlusion culling](https://www.rastergrid.com/blog/2010/10/hierarchical-z-map-based-occlusion-culling/); "GPU-Driven Rendering Pipelines", [SIGGRAPH 2015 Advances](https://advances.realtimerendering.com/s2015/index.html); [niagara](https://github.com/zeux/niagara) (MIT, Vulkan) |
| LOD | 3-4 discrete LODs per mesh at import with `meshopt_simplify` (about half the triangles each), picked by projected screen size with hysteresis. | Late 7 | [meshoptimizer](https://github.com/zeux/meshoptimizer) README, simplification section |
| Virtualized cluster geometry | Offline: clusters of ~128 triangles, grouped and simplified into a LOD DAG (model: meshoptimizer's `demo/clusterlod.h`, 960 lines, MIT). Runtime: a compute pass picks each cluster whose own error is under the threshold and whose parent's is over, culls it (frustum, normal cone, later Hi-Z), appends it to a list; one indirect instanced draw with vertex pulling. No streaming, no software rasteriser, no visibility buffer at first: those need 64-bit atomics and mesh shaders that SDL_GPU lacks. | After V0.1 | Nanite deep dive, [SIGGRAPH 2021 Advances](https://advances.realtimerendering.com/s2021/index.html); [Billions of triangles in minutes](https://zeux.io/2025/09/30/billions-of-triangles-in-minutes/); [Virtual geometry in Bevy 0.14](https://jms55.github.io/posts/2024-06-09-virtual-geometry-bevy-0-14) and [0.16](https://jms55.github.io/posts/2025-03-27-virtual-geometry-bevy-0-16); [vk_lod_clusters](https://github.com/nvpro-samples/vk_lod_clusters) |
| Clustered / forward+ lighting | Start with plain forward and a capped light list in a storage buffer. When lights grow: a 16×9×24 froxel grid, light lists built on the CPU first (no compute), then in compute. | After 7, when needed | Clustered Deferred and Forward Shading, [HPG 2012](https://doi.org/10.2312/EGGH/HPG12/087-096); [Clustered shading primer](https://www.aortiz.me/2018/12/21/CG.html) |
| Shadows (CSM) | One sun, 3-4 cascades in one 2D array texture, cascades fitted to bounding spheres and snapped to texels (no shimmer), slope-scaled bias plus normal offset, 3×3 PCF. Spot and point lights later. | Step 7 | [Cascaded Shadow Maps](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/cascaded-shadow-maps); [Common techniques to improve shadow depth maps](https://learn.microsoft.com/en-us/windows/win32/dxtecharts/common-techniques-to-improve-shadow-depth-maps); [A Sampling of Shadow Techniques](https://therealmjp.github.io/posts/shadow-maps/) |
| PBR (glTF metallic-roughness) | Exactly glTF's model: GGX specular, Smith visibility, Schlick Fresnel, Lambert diffuse; base color, metal-rough, normal, occlusion, emissive maps. Ambient: flat colour and sky first, then a prefiltered environment map with a BRDF lookup table. | Step 7 | [glTF 2.0 spec, Appendix B](https://registry.khronos.org/glTF/specs/2.0/glTF-2.0.html#appendix-b-brdf-implementation); [Filament PBR](https://google.github.io/filament/Filament.html); [Real Shading in UE4](https://blog.selfshadow.com/publications/s2013-shading-course/); [glTF Sample Viewer](https://github.com/KhronosGroup/glTF-Sample-Viewer) (Apache 2.0) as a visual check |
| Post-processing | HDR target (RGBA16F) → bloom (downsample/upsample chain) → exposure → tone map (Khronos PBR Neutral) → optional FXAA. Same chain for 2D. | Step 7 | [Next-gen post processing in CoD: AW](https://www.iryoku.com/next-generation-post-processing-in-call-of-duty-advanced-warfare/) (bloom); [Khronos PBR Neutral](https://github.com/KhronosGroup/ToneMapping); [Physically based bloom](https://learnopengl.com/Guest-Articles/2022/Phys.-Based-Bloom) |
| Render graph | Passes declare reads and writes; the graph orders them, pools transient textures by description, and drops passes nobody reads. SDL_GPU already does barriers, so no barrier logic. A few hundred lines. | Step 7, small | [FrameGraph, GDC 2017](https://www.gdcvault.com/play/1024612/FrameGraph-Extensible-Rendering-Architecture-in); [Render graphs and Vulkan](https://themaister.net/blog/2017/08/15/render-graphs-and-vulkan-a-deep-dive/) |

**RECOMMENDATION: write each one Moon's own way, in this order: frustum culling, PBR, CSM, post-processing and a tiny render graph in step 7; LOD late in 7; clustered lighting when a scene needs it; Hi-Z and cluster geometry after V0.1, on top of GPU-driven instance culling.** meshoptimizer does the offline geometry work; everything at run time is Moon's code in Slang. Keep each feature to the version in the table until a game proves it needs more.

**What would change this:** SDL_GPU adding mesh shaders, 64-bit atomics or a GPU draw count (then the cluster path can follow the full published designs); a game with large indoor scenes (pull Hi-Z earlier).

## Runtime systems

Research for nine runtime areas, checked on 2026-12-01. Versions, dates and licenses come from each project's GitHub page and release list. Sizes are measured: lines in single files, or files and kilobytes of source in folders. "Model" means Moon writes its own and reads the library to learn, with no code copied ([Licenses](../../Reference/Licenses.md#writing-our-own-from-a-model)). Effort uses the catalogue's S, M, L, XL.

Two rules in the repository shape several answers:
- **EngineGuide §15 (not for V0.1)** lists "a custom ECS", "live C++ hot reload" and "job systems". Any recommendation below that writes one of those is for after V0.1, or needs §15 changed first.
- **Licenses.md, "only open models"**: code of a source-available project may not be read. PrimeTween and DOTween fall here (see area 5).

### 1. ECS storage

Moon uses a small part of EnTT. Counted in `World/MWorld.h` and `MWorld.cpp`: `create` (also with a wanted number), `destroy`, `valid`, `emplace`, `emplace_or_replace`, `get`, `try_get`, `all_of`, `remove`, `view<A, B...>` with `each()` and `size()`, and one walk over `storage()` to list an entity's components. No groups, signals, observers, snapshots, sorting or `meta`. `World/MWorld.h` includes `<entt/entt.hpp>` in a public header, so every file that includes the world parses that header.

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [EnTT](https://github.com/skypjack/entt) 4.0.0 (2026-07-23, active) | header-only C++ ECS: sparse sets, views, groups, signals, meta, resources, graph | one fetched file, `entt.hpp`, 116,037 lines in Moon's build; source tree 96 files, 829 KB; the `entity/` parts Moon uses about 200 KB | MIT | works today; hidden behind `MWorld`; a very large header for a small use | none |
| Own sparse-set storage, EnTT as the model | an entity table with generations; one paged sparse set per component type (sparse page to dense index, dense entities and dense components, swap-and-pop removal); a type-erased base per pool for `storage()`-style walks; views that iterate the smallest pool and test the others | about 700 to 1,000 lines with tests | Moon's (MIT) | exactly the calls above, in Moon's style; pools can be made and destroyed from the reflection registry, which hot compile needs | M |
| [flecs](https://github.com/SanderMertens/flecs) 4.2.0 (2026-11-04, active) | a full ECS framework in C with a C++ API: archetypes, queries, systems, pipelines, its own reflection, REST explorer | two files: `flecs.c` 135,871 lines, `flecs.h` 38,671 lines | MIT | overlaps Moon's own world, tick groups and reflection: two ways to do each thing | L to switch |

**Recommendation: keep EnTT now; write our own from EnTT as the model after V0.1.** The part Moon uses is a sparse set, a registry and a view: well understood, well documented by EnTT's author ("ECS back and forth" blog series), and about a thousand lines. That is the "small library as a model" case in the catalogue's principles, and it removes a 116,000-line header from every file that includes the world. It also makes hot compile simpler: each pool of a game component holds code from the game module, and Moon's own pools can be torn down and rebuilt by type, through reflection. But §15 rules out a custom ECS before V0.1, and EnTT works, so this waits. When it is done: keep the same entity numbers and reuse order, run Moon Miner's recorded bit-for-bit test, and benchmark against EnTT before removing it. Iteration order may differ from EnTT's (EnTT walks dense arrays from the back), so the recorded run may need recording again if order reaches the simulation. flecs is not a fit: it brings a second world model.

**What would change this:** build time measured as a non-issue and no hot compile planned (keep EnTT for good); a game needing groups, observers or many-component queries at scale (keep EnTT); a need for relationships or prefabs inside the ECS (flecs, but Moon already has prefabs).

### 2. Data formats: TOML and JSON

Moon reads TOML with [toml++](https://github.com/marzer/tomlplusplus) in about a dozen source files. `FPropertyText` already writes deterministic TOML on its own, but three files (`FLauncherSettingsFile.cpp`, `FAssetMeta.cpp`, `FProjectDescriptor.cpp`) still write with toml++'s `toml_formatter`: two writers today. JSON: the CLI's `-Json` output is built by hand with `FString::Format` and a quoting helper (`CliProgram.cpp`). EngineGuide plans a JSON-RPC session and an MCP adapter (step 8), which must parse JSON. fastgltf, planned for 3D, brings simdjson inside it.

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| toml++ 3.5.1 (2026-11-22, active) | full TOML 1.0 parser and formatter | one file, `toml.hpp`, 19,422 lines | MIT | works; large header; a second writer | none |
| Own TOML reader and writer, toml++ and the spec as models | a reader into Moon's own value tree, and the one deterministic writer | about 1,500 to 2,500 lines | Moon's | one writer, Moon types, own error messages with line and column; conformance from [toml-test](https://github.com/toml-lang/toml-test) (MIT, active) | M |
| Own JSON writer and reader, models [yyjson](https://github.com/ibireme/yyjson) and [jsmn](https://github.com/zserge/jsmn) | escape-correct writer now; a small reader for JSON-RPC requests later | about 500 to 900 lines | Moon's | covers CLI output and MCP input; requests are tiny, speed does not matter | S, then S |
| yyjson 0.13.0 (2026-09-08) | fast C JSON reader and writer | two files: 11,675 + 8,531 lines | MIT | good, but a second value model beside TOML's | S |
| [simdjson](https://github.com/simdjson/simdjson) 5.3.0 (2026-11-22) | SIMD JSON parser | single header 256,842 lines + 81,647-line source | Apache 2.0 | far too big for CLI use; stays private inside fastgltf | S |
| [cJSON](https://github.com/DaveGamble/cJSON) 1.7.19 (2025-09) | small C JSON tree | one 3,206-line source and a header | MIT | fine model; C style | S |

**Recommendation: write our own TOML reader (model toml++, test with toml-test) and keep one writer; write our own small JSON writer now and a reader with the MCP adapter.** toml++ is a single file, so the principles make it a model. Moon owns the writer already, its files are its own, and a reader for TOML 1.0 is a few thousand lines with a public test suite. The first, cheap step is to move the three `toml_formatter` users onto Moon's writer, so there is one writer. Keep toml++ until the reader passes toml-test. TOML 1.1.0 came out on 2025-12-24; Moon's reader can accept it from the start. For JSON, the needs are small (one object per line out, small JSON-RPC requests in), so a few hundred lines of Moon code serve them; simdjson stays inside fastgltf and is never called by Moon code.

**What would change this:** people hand-edit TOML files that hit rare spec corners often (keep toml++ longer); large JSON files to read outside glTF (yyjson, used directly).

### 3. Physics: 2D and 3D

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [Box2D](https://github.com/erincatto/box2d) 3.2.0 (2026-10-19) | 2D rigid bodies, in C | 85 files, about 1.6 MB | MIT | in use, the Physics2D module | none |
| [Box3D](https://github.com/erincatto/box3d) 0.1.0 (2026-06-30; commits to 2026-11-30) | Box2D's 3D sibling, by the same author: portable C17, no dependencies; character mover, convex hulls, meshes, height fields, cross-platform determinism; task callbacks as in Box2D (`b3EnqueueTaskCallback`) | about 110 files, 2.4 MB | MIT | same design and API style as Box2D, so Physics3D can mirror Physics2D; the author calls 0.1 alpha; used by s&box | L |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) 5.7.0 (2026-11-14) | mature C++17 3D physics: rigid and soft bodies, vehicles, ragdolls, character controllers | 546 files, 4.4 MB | MIT | proven in shipped games and in Godot; larger, its own C++ style, its own job interface | L |

**Recommendation: keep Box2D; use Box3D for 3D, as already decided.** Box3D keeps one mental model across 2D and 3D: the same handles, world steps, contact events and task callbacks that Physics2D already wraps. It is smaller and has no dependencies. The 3D step (7) is far off, so Box3D has time to mature. Pin a commit, not only a tag, and read its changes when updating.

**What would change this:** when step 7 starts, Box3D is still alpha with open stability bugs, or lacks a feature the 3D sample needs (vehicles, ragdolls, soft bodies). Then use Jolt.

### 4. Audio

Today: SDL3 audio streams, a small own mixer, `.wav` only ([Audio](../../Reference/Audio.md)). Next: buses, music streamed from compressed files, sounds placed in the world, loops that pause with the world.

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| SDL3 streams + own mixer (today) | SDL converts formats and resamples; Moon mixes | small, Moon's | zlib (SDL), Moon's | already built and tested; grows in place | M to add buses, streaming, spatial |
| [miniaudio](https://github.com/mackron/miniaudio) 0.11.26 (2026-10-31) | devices, decoding, node graph mixer, spatializer, resampler | one file, `miniaudio.h`, 96,949 lines | public domain or MIT-0 | a second device layer beside SDL3; best as a model for groups, attenuation and the spatializer | M as a model |
| [SDL3_mixer](https://github.com/libsdl-org/SDL_mixer) 3.2.6 (2026-11-30) | SDL's own mixer: tracks, streaming, positional audio | its own build; vendors dr_libs and stb_vorbis; optional codecs include LGPL ones (mpg123, game-music-emu, FluidSynth) that must stay off | zlib | would replace Moon's mixer rather than grow it | M |
| [SoLoud](https://github.com/jarikomppa/soloud) | audio engine with buses, filters, 3D | many files | zlib/libpng | last release 2020-02-07, last commit 2024-08: dormant | not advised |
| [stb_vorbis](https://github.com/nothings/stb) | Ogg Vorbis decoder | one file, 5,720 lines | public domain or MIT | hard codec, one file: use directly | S |
| [dr_wav, dr_flac, dr_mp3](https://github.com/mackron/dr_libs) (active) | WAV, FLAC, MP3 decoders | one file each: 8,704 / 13,096 / 5,241 lines | public domain or MIT-0 | WAV stays Moon's own; FLAC and MP3 only if a game needs them | S each |

**Recommendation: keep SDL3 streams and our mixer, grow it with miniaudio as the model, and use stb_vorbis directly for one compressed format, Ogg Vorbis.** The mixer is already Moon's and is the simple part; codecs are the hard part, so the decoder is used, not rewritten. One compressed format keeps "one way": Ogg Vorbis is the common choice for game music and effects, open and patent-free, and stb_vorbis is a single file. This changes the catalogue's line "dr_libs: use" to "stb_vorbis: use; dr_flac only if lossless is needed". Spatial basics are small and Moon's own: a listener (the active camera), a position per sound, distance attenuation with a min and max distance (inverse, linear or exponential, the same three models as OpenAL and miniaudio), equal-power stereo panning from the angle to the listener, and Doppler later. Streaming: decode music in chunks into an SDL stream from the audio update, not on the main thread's step. stb_vorbis has had bugs with hostile files; Moon only decodes its own content, so this is acceptable.

**What would change this:** a game needs effects on buses (reverb, low-pass) or HRTF 3D sound (take more from miniaudio's node graph, still as a model); MP3 or FLAC files must be imported as they are (add dr_mp3 or dr_flac).

### 5. Animation

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Own tween library | tweens, sequences, handles, easing, reflected-property targets, a world subsystem | Moon's | Moon's | planned in the catalogue (step 4) | M |
| [tweeny](https://github.com/mobius3/tweeny) 4.2.0 (2026-10-27) | C++ header-only tweening | 28 headers, 170 KB | MIT | model for typed multi-value tweens and easing | model |
| [LitMotion](https://github.com/annulusgames/LitMotion) (active) | Unity tweens with data-oriented storage; fastest in [public benchmarks](https://github.com/AnnulusGames/TweenPerformance) | C# | MIT | open code model for the fast, allocation-free design | model |
| [PrimeTween](https://github.com/KyryloKuzyk/PrimeTween) (active) | allocation-free Unity tweens | C# | custom, source-available: "not allowed: distribute PrimeTween's source code" | docs and behaviour only; its code may not be read under Licenses.md | docs only |
| DOTween | the most used Unity tween library | C# | own license, not an allowed one | docs and behaviour only (API shape, sequences) | docs only |
| Own sprite flipbooks | frames from a sheet, per-frame durations, frame events | small | Moon's | planned (step 4) | M |
| [ozz-animation](https://github.com/guillaumeblanc/ozz-animation) 0.17.0 (2026-08-01) | skeletal runtime: SoA SIMD sampling, blending, compression, local-to-model jobs | runtime about 29 files, 200 KB, plus a 580 KB base and math library | MIT | model for skeletal animation after step 7 | XL |

**What makes PrimeTween fast (from its public README and benchmarks):** a tween is a small struct handle, not an object; all tween state lives in a pool sized ahead (`SetTweensCapacity`), so nothing is allocated while the game runs; a finished tween is dead and its handle says so (`isAlive`), so stale handles are safe; callbacks take a target parameter instead of capturing closures, which would allocate; settings are plain value structs; one manager updates every tween in one loop. LitMotion goes further with flat arrays per value type.

**Recommendation: write our own tween library and flipbooks; ozz-animation as the model for skeletal animation, later.** In Moon's terms: `FTweenHandle` is an index and a generation, as `MEntity` is; tween state is plain data in dense arrays in a world subsystem, one array per value type; easing is an enum switch; a target is a reflected property path resolved once at start, or a typed setter with a target pointer, never a heap closure per tween; sequences are tween ranges in the same arrays. Read PrimeTween and DOTween only for API shape and behaviour, as Licenses.md requires; read tweeny and LitMotion code freely.

**What would change this:** none for tweens and flipbooks. For skeletal: if 3D characters come before step 7 and time is short, ozz-animation could be used directly (MIT), against the principle.

### 6. Navigation and AI

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [Recast and Detour](https://github.com/recastnavigation/recastnavigation) 1.6.0 (2023-05-21; commits to 2026-02) | navmesh building from geometry (Recast), path queries (Detour), crowds, tile cache | not single-file: Recast 14 files 314 KB, Detour 16 files 287 KB, DetourCrowd 12 files 119 KB, DetourTileCache 4 files 89 KB | zlib | large and hard (voxelization, regions, contours, polygon meshes): use | L |
| Own grid A* | A* on a tile grid with 4 or 8 neighbours, octile distance, a binary heap | about 200 to 300 lines | Moon's | enough for 2D games and Moon Miner's drones | S |
| Own state machine | states, transitions with conditions, enter/exit, reflected parameters | small | Moon's | game states and simple AI; shared later with animation | S to M |
| Own behaviour trees, models [BehaviorTree.CPP](https://github.com/BehaviorTree/BehaviorTree.CPP), [LimboAI](https://github.com/limbonaut/limboai), [Beehave](https://github.com/bitbrain/beehave) | sequence, selector, decorators, blackboard | Moon's | MIT (all three models, active) | BehaviorTree.CPP brings XML and other dependencies; the idea is small | L with an editor |

**Recommendation: own grid A* and state machine first; own behaviour trees later; use Recast and Detour for 3D navmeshes.** A* on a grid and a state machine are textbook algorithms ([Red Blob Games](https://www.redblobgames.com/pathfinding/a-star/introduction.html) explains A* well) and serve 2D games. Navmesh building is a hard problem with one good open solution, so it is used. Fetch only the `Recast/` and `Detour/` folders of a pinned commit (add `DetourCrowd/` with crowds); the last tag is from 2023, but the repository is maintained.

**What would change this:** a 2D game with large open areas and many agent sizes (Recast can also build from 2D shapes extruded to 3D); a game that needs crowds early.

### 7. Scripting: hot compile and Lua

> **Decided differently:** no live C++ reload; a rebuild and a fast restart instead, and reloading only for Lua scripts ([Decided](#decided), point 2).

Today every engine and game module is a static library (`EngineModule.cmake`), so hot compile first needs the game module as a shared library in Development builds.

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Shared-library reload, own, [cr.h](https://github.com/fungos/cr) as the model | build the game module again; load a copy under a new name; keep state across the swap; roll back on a crash | cr.h: one file, 2,083 lines; Linux, macOS, Windows; active (2026-06) | MIT | fits Moon: state is already reflected data | M |
| In-process patching, [jet-live](https://github.com/ddovod/jet-live) | patches changed functions in the running program from recompiled objects; relocates statics | many files | MIT | Linux and macOS on x86-64 only; macOS broken since 10.14 by its own README; no Windows | M to L |
| [Runtime Compiled C++](https://github.com/RuntimeCompiledCPlusPlus/RuntimeCompiledCPlusPlus) | per-class reload through an object factory | many files | zlib | asks game classes to follow its interface | M |
| Live++ (behind Unreal's Live Coding) | commercial function patching for Windows | n/a | **proprietary**: concepts from public docs only | not allowed as code or model | n/a |
| [Lua](https://www.lua.org) 5.5.0 (2025-12-22); 5.4.8 maintained | the reference interpreter, in C | about 60 C files, about 30,000 lines; release tarball from lua.org, `src/` only | MIT | small, portable, standard language; global declarations in 5.5 | M with bindings |
| [LuaJIT](https://github.com/LuaJIT/LuaJIT) (v2.1 branch, no releases, "rolling") | fast JIT for the Lua 5.1 language | 153 files, 2.5 MB, hand-written assembly per CPU | MIT | old language, no tagged releases, JIT not allowed on some platforms | M |
| [Luau](https://github.com/luau-lang/luau) 0.748 (2026-11-20) | Roblox's Lua: sandboxing, gradual types | C++, about 110 files, 2 MB (VM, compiler, AST) | MIT | larger, its own dialect; the catalogue already leaves it out | M |
| [sol2](https://github.com/ThePhD/sol2) | C++ Lua binding layer | 117 headers, 1.1 MB; last commit 2025-03 | MIT | model only for the binding shape | model |

**Recommendation: hot compile by reloading the game module as a shared library, with state kept through reflection (own code, cr.h as the model); Lua 5.5 later, with bindings generated from reflection (sol2 as the model).** Moon's components, behaviour properties and subsystem properties are already reflected and already save as property text for scenes. A reload can do: save the play world's game-owned state to memory with the scene writer; destroy behaviours and the component pools of game types (their destructors and vtables live in the old library); unregister the game's types; unload; load a copy with a new name (dlopen caches by path; Windows locks the PDB); register again; read the state back. From cr.h take the versioned copy, the crash rollback and the Windows PDB handling. Pointers into game code that live outside reflection (callbacks, tween targets, delegates) must be cleared or rebuilt; that is the main design work. This is the Unity domain-reload idea with reflection, simpler than patching functions in place, and it works on Linux and Windows. §15 rules out live hot reload for V0.1; the catalogue puts it in step 6. For Lua, 5.5 is the current standard Lua, small, and fetched as one release archive; binding comes from C++26 reflection, so no hand-written glue.

**What would change this:** reflection cannot cover a game's state (then keep the world and reload only behaviours); Windows development first (PDB and locking work rises); a game needs heavy scripting speed (LuaJIT) or a sandbox for untrusted mods with types (Luau).

### 8. Networking (later only)

| Option | One line | License |
| --- | --- | --- |
| [ENet](https://github.com/lsalzman/enet) (commits to 2026-06) | small reliable UDP with channels, about 18 files, 218 KB of C, no encryption | MIT |
| [GameNetworkingSockets](https://github.com/ValveSoftware/GameNetworkingSockets) 1.6.1 (2026-10-03) | Valve's messages over UDP with encryption and P2P; 169 files, 5.6 MB, plus protobuf (BSD 3, Abseil Apache 2.0 for protobuf 22+) and OpenSSL or libsodium | BSD 3-clause |
| [yojimbo](https://github.com/mas-bandwidth/yojimbo) 1.16.1 (2026-11-20) | secure client/server for action games; bundles libsodium (ISC) and tlsf (BSD); 74 files, 2.6 MB | BSD 3-clause |

**Recommendation: later, ENet** (small; as a model or used directly when networking starts). The catalogue's "GameNetworkingSockets: use, later" is the heavy choice; take it only if a game needs encryption, P2P or Steam. **What would change this:** a game that ships on Steam with relay servers (GNS).

### 9. Jobs and threading

| Option | What it is | Size, single file | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Own small job system | worker threads, a parallel-for over ranges, task counters to wait on, the waiting thread helps | about 400 to 600 lines | Moon's | also feeds Box2D's and Box3D's task callbacks (`enqueueTask`, `finishTask`) and Jolt's job interface | M |
| [enkiTS](https://github.com/dougbinks/enkiTS) 1.12 (2026-07-04) | task scheduler: task sets split into ranges, pinned tasks, priorities, dependencies | two files: `TaskScheduler.cpp` 1,543 lines, `TaskScheduler.h` 583 lines | zlib | model: small, clear, games-focused | model |

**Recommendation: later, our own small job system, with enkiTS as the model.** It is about two thousand lines in two files, so it is a model by the principles. Moon's first user would be physics (Box2D's worker callbacks), then asset loading and audio decoding. §15 rules out job systems for V0.1, and one thread is enough for Moon Miner today. Keep the simulation's results independent of thread count, so the recorded bit-for-bit test still holds.

**What would change this:** a measured frame-time problem in physics or loading before V0.1 (then the job system comes forward, still small).

## Tools and pipeline

Checked on 2026-12-01. Release dates, licenses and sizes come from each project's GitHub page and license file. Line counts come from the current main-branch files. "Fit" is judged against the principles in the Feature Catalogue: keep it simple, one choice per area, small libraries are models, large hard libraries are used, permissive licenses only.

Effort: S = days, M = a week or two, L = a month.

### 1. Platform layer

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [SDL3](https://github.com/libsdl-org/SDL) 3.4 (3.4.22 released 2026-12-01) | windows, input, audio, GPU, files, threads, processes, dialogs | large, needs its own build | zlib (bundled `hidapi` taken as BSD) | already in use; large and hard | none |

What SDL3 3.4 already gives, checked in its headers, so Moon needs no extra library for it:

| Need | SDL3 API |
| --- | --- |
| file and folder dialogs | `SDL_ShowOpenFileDialog`, `SDL_ShowSaveFileDialog`, `SDL_ShowOpenFolderDialog` |
| child processes with pipes (Build & Run, the CLI under the MCP adapter) | `SDL_CreateProcess`, `SDL_CreateProcessWithProperties` |
| async file reads (asset streaming without a thread pool of our own) | `SDL_AsyncIO`, `SDL_LoadFileAsync`, `SDL_AsyncIOQueue` |
| save-game and read-only game data folders | `SDL_OpenUserStorage`, `SDL_OpenTitleStorage`, `SDL_GetPrefPath` |
| folder listing, globbing, file info, copy, rename | `SDL_EnumerateDirectory`, `SDL_GlobDirectory`, `SDL_GetPathInfo`, `SDL_CopyFile`, `SDL_RenamePath`, `SDL_GetUserFolder` |
| threads, mutexes, atomics, thread-local storage | `SDL_thread.h`, `SDL_mutex.h`, `SDL_atomic.h` |
| timers, wall-clock time, date and time format preferences | `SDL_GetPerformanceCounter`, `SDL_GetCurrentTime`, `SDL_GetDateTimeLocalePreferences` |
| GPU (Vulkan, D3D12, Metal) | `SDL_gpu.h` |
| gamepad database | about 830 mappings built in; `SDL_AddGamepadMappingsFromFile` adds more |
| the player's languages (localization default) | `SDL_GetPreferredLocales` |
| crash and error dialogs | `SDL_ShowSimpleMessageBox` |
| small checksums | `SDL_crc32`, `SDL_crc16`, `SDL_murmur3_32` |
| text encoding conversion | `SDL_iconv` |
| routing SDL's own log into Moon's log | `SDL_SetLogOutputFunction` |
| open a web page, clipboard, tray icon, RAM and CPU count | `SDL_OpenURL`, `SDL_SetClipboardText`, `SDL_CreateTray`, `SDL_GetSystemRAM` |

What SDL3 does **not** give: a file watcher (no watch API in `SDL_filesystem.h` or `SDL_storage.h`), GPU timestamp queries (none in `SDL_gpu.h` 3.4; only fences), networking (SDL_net is a separate library), compression, JSON, and stack traces or minidumps.

**RECOMMENDATION: keep.** SDL3 is the one large library that removes the most platform code. Before adding any library for files, dialogs, processes, async IO, storage, threads, time, locale or checksums, use the SDL3 call above. Wrap each one once in Moon's own types, as the engine already does.

**What would change this decision:** a target SDL3 does not support (none planned), or SDL_GPU lacking a feature the renderer needs, such as timestamp queries (see area 3).

### 2. Tests

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [doctest](https://github.com/doctest/doctest) 2.5.3 (2026-07-06) | single-header test framework | 1 file, 9,119 lines | MIT | in use; fastest compile of the three; custom reporters | none |
| [Catch2](https://github.com/catchorg/Catch2) 3.16.1 (2026-10-08) | full test framework: generators, matchers, benchmarks | compiled library, many files (2-file amalgamation exists) | BSL-1.0 (allowed) | more than Moon needs; slower builds | M to switch |
| Own tiny runner, doctest as model | registration, `CHECK`/`REQUIRE`, filters, JSON output | about 600 to 900 lines | MIT (Moon) | matches the "models first" rule | M |

Notes:
- doctest is a single file, so by the catalogue's rule it is a model candidate. It is also test-only and never ships ([Licenses](../../Reference/Licenses.md) keeps it under `Licenses/Tests/`). Replacing it gives players nothing.
- The hard parts of a runner are expression decomposition (`CHECK(a == b)` printing both values) and subcases. doctest solves both well.
- doctest supports custom reporters (`REGISTER_REPORTER`). A small Moon reporter can write one JSON object per test, the same shape as the CLI's JSON.

In-editor test runner panel (TestRunner board):
- Runs `Build.sh --test` or each `*Tests` program through `SDL_CreateProcess`, reads the JSON lines from the pipe, and fills a tree: suite, test case, result, time, failing file and line.
- Click a failure to open the file at the line. Rerun one test with doctest's `--test-case=` filter.
- Smoke runs and autopilot runs report through the same JSON shape. Screenshot compare comes later.
- Agents read the same JSON from the CLI.

**RECOMMENDATION: keep doctest; write a Moon JSON reporter for it; build the panel on that JSON.** This keeps one test framework and one result format for the panel, CI and agents. The reporter is small (S). The panel is M.

**What would change this decision:** doctest going unmaintained, its macros clashing with the coding standard, or a wish to register tests through reflection. Then write a tiny own runner with doctest as the model.

### 3. Profiling (Moon Insights)

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Own capture + overlay (built) | `ENGINE_TRACE_*`, 600-frame history, Insights panel | Moon code | MIT | already one look with the editor | done |
| [Tracy](https://github.com/wolfpld/tracy) 0.15.0 (2026-11-05) | frame profiler: client, network streaming, large viewer, GPU zones | large repo; client is one translation unit | BSD 3-clause | model for streaming, GPU zones, viewer layout | model only |
| [Optick](https://github.com/bombomby/optick) 1.4 | frame profiler with viewer | medium | MIT | last release 2022, last push 2024: weak model | model only |
| [Superluminal](https://superluminal.eu) | commercial sampling profiler | closed | proprietary | public concepts only: merges sampling with instrumentation | ideas only |
| [Chrome trace event JSON](https://perfetto.dev/docs/getting-started/other-formats) | array of events with `ph`, `ts`, `pid`, `tid` | a format | open | export so traces open in [Perfetto UI](https://ui.perfetto.dev) | S |

Notes:
- Perfetto reads the JSON format "best effort" and calls it legacy, but it works. It needs zones that nest perfectly. Moon's scoped zones already do.
- SDL_GPU 3.4 has no timestamp queries (checked in `SDL_gpu.h`). The only GPU timing today is whole-frame time from fences. Per-pass GPU zones need SDL to add queries, or a small upstream contribution.

The simplest useful profiler, in order:
1. What is built: frame graph, timeline, timers table.
2. Save and open `.mtrace` (a binary dump of the history) (S).
3. Export to Chrome trace JSON with the same JSON writer as the CLI (S). This gives a second viewer for free.
4. The standalone viewer: the existing panel in its own program, plus zoom and pan and frame ranges (M).
5. Counters as small graphs, log lines linked to frames (S).
6. Whole-frame GPU time from fences in step 7; per-pass GPU zones when SDL_GPU has queries (M).
7. Live streaming over a local socket, memory tracking: later.

**RECOMMENDATION: write our own from models (Tracy for streaming and GPU zones), and add Chrome JSON export.** The capture API is done and cheap. Files plus JSON export give most of the value for little work. Tracy shows how to do GPU zones and streaming well, and its BSD license allows reading it.

**What would change this decision:** a need for sampling (finding hot spots without zones), deep memory analysis, or console targets. Then pointing users at Tracy as an outside tool is cheaper than building it.

### 4. File watching for hot reload

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Own: inotify (Linux), ReadDirectoryChangesW (Windows), FSEvents (macOS, later) | native change events | about 300 to 500 lines | MIT (Moon) | fits; Linux and Windows first | M |
| [dmon](https://github.com/septag/dmon) | single-header watcher for Linux, Windows, macOS | 1 file, 1,793 lines | BSD 2-clause | best model: small and readable | model |
| [efsw](https://github.com/SpartanJ/efsw) | watcher library with kqueue and a polling fallback | about 50 files | MIT | second model: polling fallback, batching | model |
| Polling with SDL3 | scan `Content` with `SDL_EnumerateDirectory` and `SDL_GetPathInfo` | about 100 lines | MIT (Moon) | no platform code at all | S |

Confirmed: SDL3 has no file watcher.

Things the models handle that Moon's version must handle too:
- inotify does not watch subfolders. Add one watch per folder, and add new ones when folders appear.
- Many editors save by writing a temp file and renaming it. Listen for "closed after write" and "moved in", not only "modified".
- Events come in bursts. Wait about 200 ms of quiet before reloading a file.
- The event queue can overflow. Then rescan the whole folder, like the polling version.
- ReadDirectoryChangesW watches a whole tree with one call, but its buffer can overflow too.

**RECOMMENDATION: write our own, with dmon as the main model and efsw as the second.** Start with the polling scan (S); it works everywhere and is also the overflow fallback. Then add inotify and ReadDirectoryChangesW behind the same `FFileWatcher` interface. Watch only `Content` and `Config`, only in the editor and in Development builds.

**What would change this decision:** a very large `Content` folder, where native events are needed from the start, or macOS becoming a first target (FSEvents first).

### 5. Node-graph widget

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [imgui-node-editor](https://github.com/thedmd/imgui-node-editor) 0.9.4 (2026-10-14) | nodes, pins, links, zoom, pan, selection, groups | main file 6,346 lines plus a canvas file and helpers | MIT | best model for zoom (its canvas scales draw data) | model |
| [imnodes](https://github.com/Nelarius/imnodes) 0.5 (2022; pushes in 2026) | smaller node graph: nodes, pins, links, minimap | 1 file, 3,326 lines | MIT | simplest model; no zoom in the main line | model |
| ImGuizmo `GraphEditor` | small graph editor | 1 file, about 45 KB | MIT | third reference only | model |
| Own widget on the UI layer | one `SNodeGraph` for materials, behaviours and state machines | about 1,500 to 2,500 lines | MIT (Moon) | one widget for every graph | L |

Notes:
- Zoom is the hard part over Dear ImGui. imgui-node-editor solves it by transforming the draw list of the canvas. imnodes does not zoom.
- The data model (graph, nodes, pins, links, undo) belongs in Moon's data folder for the tool. The widget only draws and reports edits, as the tool-folder rule asks.

**RECOMMENDATION: write our own from models.** Take the data model and interaction from imnodes (small, clear). Take the canvas zoom from imgui-node-editor. Build it once, with the material editor in step 7 as its first user.

**What would change this decision:** nothing in the license or size. Only a very feature-rich graph need (comments, groups, reroute nodes, search) earlier than planned would raise the effort.

### 6. Plots and the curve editor

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| [ImPlot](https://github.com/epezent/implot) 1.1 (2026-10-25) | full plotting library: many plot types, axes, legends | about 9,500 lines in two main files | MIT | model for axes, ticks, pan and zoom | model |
| ImGuizmo [`ImCurveEdit`](https://github.com/CedricGuillemet/ImGuizmo) 1.10 (2026-05-11) | small curve editor | 1 file, 466 lines | MIT | model for key editing | model |
| ImGuizmo `ImSequencer` | small timeline | about 30 KB | MIT | model for timelines later | model |
| Own on the UI canvas | line graph, bar graph, curve editor | about 800 to 1,200 lines | MIT (Moon) | Insights already draws its own frame graph | M |

**RECOMMENDATION: write our own from models.** Moon needs three things: a line or bar graph (Insights counters, the frame graph that already exists), axes with "nice" tick steps and pan and zoom (from ImPlot), and a curve editor with keys and tangents (from ImCurveEdit). One `SGraphView` widget covers all three. ImPlot's many plot types are not needed.

**What would change this decision:** a need for scientific-style plots (heat maps, histograms, many series) in tools. That is unlikely for Moon.

### 7. Asset cooking and packaging

| Option | What it is | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Own simple archive (`.mpak`) | header, table of contents by asset id, aligned data blobs | about 300 to 500 lines | MIT (Moon) | exactly what is needed; one reader | M |
| zip via [miniz](https://github.com/richgel999/miniz) 3.1.2 | zlib and zip in C | about 10,000 lines; shipped as 2 amalgamated files | MIT | any tool opens the package; deflate is slow to unpack | model or use |
| [PhysFS](https://github.com/icculus/physfs) 3.2.0 (2022) | virtual file system over zip, 7z and others | 45 source files, about 950 KB | zlib | far more than needed | no |
| No compression | store cooked data as is | none | none | textures are compressed per asset already | none |
| [zstd](https://github.com/facebook/zstd) 1.6.0 (2026-11-23) | strong, fast compressor | large; single-file `zstd.c` builds exist | BSD (dual with GPLv2; take BSD) | already bundled inside Basis Universal | use |
| [lz4](https://github.com/lz4/lz4) 1.11.1 (2026-11-10) | very fast compressor | `lz4.c` 3,080 lines | BSD 2-clause in `lib/` (rest GPL) | a second codec; not needed | no |
| [xxHash](https://github.com/Cyan4973/xxHash) 0.8.4 (2026-09-19) | fast non-crypto hash | 1 header, 5,219 lines | BSD 2-clause (library; CLI is GPL) | model for a 64-bit hash | model |

Notes:
- [Basis Universal](https://github.com/BinomialLLC/basis_universal), already a candidate for textures, ships zstd as single files in its `zstd/` folder (`zstd.c`, and `zstddeclib.c` for decoding only) for KTX2 supercompression. If Basis comes in, zstd is in the build anyway. One codec for the whole engine then costs nothing.
- How small engines do it: Godot's `.pck` is a header, a file table and the data, uncompressed by default, with textures compressed per asset. Quake's `.pak` is a header and a file table. Neither needs zip.
- Hashing: a 64-bit hash for cook cache keys and change checks. xxHash's XXH64 part is small and clear; XXH3 is much more complex and not needed. `SDL_crc32` covers simple integrity checks.

**RECOMMENDATION: write our own archive; no compression at first; zstd later only through Basis Universal; own 64-bit hash with XXH64 as model.** Development builds read cooked loose files from a folder. Shipping builds read one `.mpak`: a header, a table sorted by asset id (offset, size, codec, hash), and blobs aligned so they can be read with `SDL_AsyncIO` straight into place. A codec field per entry leaves room for zstd without a format change.

**What would change this decision:** package size becoming a problem before Basis Universal arrives (then add zstd on its own), or modding needs where players must open packages with normal tools (then zip).

### 8. Hot reload, crash reporting, logging, localization, MCP

| Area | Option | Size | License | Fit | Effort |
| --- | --- | --- | --- | --- | --- |
| Hot reload of assets | own: watcher (area 4) plus handles that swap their payload | Moon code | MIT | the catalogue's plan | M |
| Crash reporting | own: signal handler (Linux) and unhandled-exception filter (Windows) that writes a stack trace to the log and shows `SDL_ShowSimpleMessageBox` | about 200 lines | MIT | enough for development | S |
| Crash reporting | Windows minidumps with `MiniDumpWriteDump` (part of Windows) | small | system | later, with Windows | S |
| Crash reporting | [Crashpad](https://chromium.googlesource.com/crashpad/crashpad) or [sentry-native](https://github.com/getsentry/sentry-native) | large | Apache 2.0, MIT | only for released games with a server | later |
| Logging | own log (exists), formatted with `std::format` through `FString::Format` | Moon code | MIT | keep; route SDL's log in with `SDL_SetLogOutputFunction` | none |
| Localization | own string tables: one TOML file per language, keys, simple plural rules for the languages shipped | about 500 lines | MIT | matches the catalogue | M |
| Localization | [ICU](https://github.com/unicode-org/icu) | very large: library plus about 30 MB of data | Unicode license (permissive) | **too large**; flag | no |
| Localization | [HarfBuzz](https://github.com/harfbuzz/harfbuzz) | large | Old MIT | only for scripts that need shaping | later |
| JSON | own `FJsonWriter` and `FJsonReader` | about 500 lines | MIT | one JSON for CLI, MCP, test reporter, trace export | S |
| JSON models | [jsmn](https://github.com/zserge/jsmn) (471 lines, MIT), [json.h](https://github.com/sheredom/json.h) (Unlicense), [cJSON](https://github.com/DaveGamble/cJSON) (3,206 lines, MIT) | small | permissive | models for the reader | model |
| MCP adapter | own: newline-delimited JSON-RPC 2.0 over stdin and stdout, mapped onto the command registry | about 400 lines plus JSON | MIT | the Engine Guide's plan | M |

Notes:
- The CLI builds JSON by hand today (`FString::Format` with a `Quote` helper) and has no JSON reader. MCP needs both. One small writer and reader replaces the hand-built strings.
- The reader must handle `\uXXXX` escapes with surrogate pairs and numbers as `double` and 64-bit integers. It does not need streaming or speed.
- MCP: the newest dated spec is [2026-07-28](https://modelcontextprotocol.io/specification/2026-07-28/basic/transports/stdio). Its stdio transport is newline-delimited JSON-RPC. It adds a `server/discover` call, and clients may still use the older `initialize` handshake ([2025-11-25](https://modelcontextprotocol.io/specification/2025-11-25/basic/transports)). Support both; nothing but MCP messages may be written to stdout, so logs go to stderr.
- C++ stack traces: `std::stacktrace` exists in GCC but has lived in a separate library (`-lstdc++exp`). Check its state in GCC 16 before using it; glibc's `backtrace()` is the fallback on Linux.
- Localization: `SDL_GetPreferredLocales` picks the default language. Pseudo-localization (long, accented fake text) is a cheap first feature for finding layout bugs.

**RECOMMENDATION: write our own for all five.** Each is small, and each fits Moon's own types better than a library would. Do JSON first, since the MCP adapter, the test reporter and the trace export all need it. Leave Crashpad, ICU and HarfBuzz out until a shipped game needs them.

**What would change this decision:** a released game with players (then a crash server and Crashpad or sentry-native), or a language with complex shaping such as Arabic or Hindi (then HarfBuzz; still not ICU).

### 9. Build and compilers

| Option | What it is | License | Fit | Effort |
| --- | --- | --- | --- | --- |
| CMake + [Ninja](https://github.com/ninja-build/ninja) 1.13.2 | build generator and runner | BSD 3-clause, Apache 2.0 | in use; hidden behind `engine_module` | none |
| [ccache](https://github.com/ccache/ccache) 4.14.4 (2026-11-30) | compile cache | GPL 3 (a build tool, never shipped, so the rules do not apply) | in use when installed | none |
| mold | fast linker on Linux | MIT | in use when installed | none |
| CMake unity builds (`UNITY_BUILD`) | compiles several `.cpp` files as one | part of CMake | can halve clean builds; can hide missing includes | S, optional |

C++26 reflection support, December 2026:

| Compiler | P2996 reflection | Source |
| --- | --- | --- |
| GCC 16 | yes (marked partial on cppreference); `-freflection` | [cppreference C++26 support](https://en.cppreference.com/w/cpp/compiler_support/26) |
| Clang (upstream) | **No**; expansion statements partial in Clang 23 | [Clang C++ status](https://clang.llvm.org/cxx_status.html) |
| Clang, Bloomberg fork | experimental | [bloomberg/clang-p2996](https://github.com/bloomberg/clang-p2996) |
| MSVC | no public support, no date | cppreference (empty cell) |

Windows options:
- **GCC 16 with MinGW-w64 (UCRT).** The same compiler as Linux, so reflection works. SDL3 supports MinGW. Two ways to get it: MSYS2 on Windows ([packages.msys2.org](https://packages.msys2.org/base/mingw-w64-gcc); check that the UCRT64 repo has moved to GCC 16), or cross-compiling from Linux ([Arch's mingw-w64-gcc](https://archlinux.org/packages/extra/x86_64/mingw-w64-gcc/) is 16.2) and testing under Wine or on a Windows machine. Downside: GCC writes DWARF debug info, not PDB, so the Visual Studio debugger cannot debug it; use gdb, or lldb, or an editor front end for them. RenderDoc works with any compiler.
- **clang-cl or MSVC.** Better Windows debugging, but no reflection. Moon would need a second path for `MPROPERTY` (a code generator), which breaks "one way to do each thing".

**RECOMMENDATION: keep CMake, Ninja, ccache and mold. For Windows, use GCC 16 with MinGW-w64, cross-compiled from Linux first.** Cross-compiling gives a Windows build in CI without a Windows machine. `Build.bat` should call the MSYS2 GCC, not MSVC. Try unity builds only if clean builds get slow.

**What would change this decision:** upstream Clang shipping P2996 (then clang on Windows gives PDB and Visual Studio debugging), or MSVC shipping it. Recheck at each Clang release (Clang 23 already has partial expansion statements).
