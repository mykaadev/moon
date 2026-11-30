# UI Framework

**Status:** the UI module with the style, the fonts, the icons and the core widgets; the Launcher rebuilt on it; the panel registry with docking, a default layout, a Window menu, and the open state kept per user; the developer overlay in games. Next: saving where panels sit (the layout file format waits for approval), then the editor widgets.

## Goal

One UI layer for everything with a user interface: the Launcher, debug panels in games, the editor, Insights, and plugins. Each draws with the same widgets, so the look, the density and the behavior are the same everywhere, and a plugin's panel fits in without extra work.

The look is the approved **Moon UI language** from the [interface design canvas](UI/README.md): dark graphite surfaces, one moonlight accent, Inter and JetBrains Mono, compact rows with striped backgrounds.

## Decisions

| Decision | Why |
| --- | --- |
| Immediate-mode widgets on Dear ImGui, wrapped in `FUI` | ImGui fits the frame loop and is already in every application. Wrapping it gives one style, one vocabulary, and engine types in the API |
| No ImGui type in public headers | Tools and plugins depend on the engine's API, not on ImGui's, so ImGui can be upgraded or replaced behind it |
| A `UI` runtime module below `Engine` (`Core ← UI ← Engine`) | Every application gets the style when it starts; games can use it for debug panels; the module needs no window or renderer of its own |
| The UI context lives on the ImGui context (`ImGuiIO::UserData`) | The coding standard accepts the ImGui context as a global by design. Widgets find the context there, so calls take no context argument, and no new global exists |
| Fonts compiled into the program with C++26 `#embed` | No font files to find at run time, in any program or game |
| Subsets of Inter, JetBrains Mono and Lucide, committed with their licenses | 183 KB in total, instead of 34 MB of font archives downloaded into every build folder |
| Sizes in design pixels; regions in screen pixels | Spacings read like the design (`Space(8)`); region sizes come from the space that is left, which is already in pixels |
| ImGui's docking branch, pinned by hash | The editor needs dockable panels and saved layouts. The branch is the same release with docking added |
| Every action that has a command shows it (`FUI::CommandLine`) | Agent-native: what a person does in the UI, an agent or a script can do from a terminal |

## What is built

- `FUIStyle` with the color tokens and the compact and comfortable metrics of the design, the user's scale on top of the display scale.
- `MUIContext`: fonts, style, notifications; created by `MApplication`.
- `FUI` widgets: text in tones and fonts, buttons in four kinds, icon buttons, sidebar items, checkboxes, switches, segmented controls, text and search fields, number fields with units, cards, badges, initials tiles, tooltips, progress bars, striped tables with selectable rows, property grids, striped logs, tabs, floating windows, full-window layouts, panels with title strips, notifications, confirm dialogs, command-line twins.
- The Launcher v2 layout from the design: sidebar, project list with status badges, details, configuration control, build log, new-project form with template cards and live name checks.
- The panel registry (`FUIPanelRegistry`): panels with ids, groups, icons and default docks; a dock space over the window with the center left to the game; the default layout built with ImGui's DockBuilder; menu widgets and the Window menu; which panels are open, saved per user as TOML.
- The developer overlay of games (F1): a menu bar, the engine's Stats and Log panels, and the games' own panels, Sandbox and Moon Miner.

## Findings

- **Contrast.** Every text color passes 4.5:1 on panels, striped rows, section headers, popups and fields; a test keeps it so. Faint text on a hovered row is 4.3:1. Faint text is for hints and disabled items, which WCAG exempts, so the tokens stay as designed.
- **Font sizes.** ImGui sizes a font by its line height; design tools size it by the em. Inter's line is 1.21 em and JetBrains Mono's is 1.32 em, so 12 px Inter and 11 px Mono both draw at a 14.5 px line, and the UI converts the design's em sizes.

## What comes next

In the order the roadmap needs them:

1. **Layout files (before the editor):** where panels sit, saved and restored. The canvas proposes a TOML file with a flat list of split and tab-stack nodes, presets in `Engine/Config/Layouts`, user layouts in `<Project>/Saved/Layouts`, and a Layouts section in the Window menu; it waits for approval. The registry already keeps the open state, and the default layout is built from the tree, not from `imgui.ini`, as the proposal asks.
2. **Commands in the UI (step 5):** menus and toolbars built from the command registry, with icons, shortcuts and tooltips from each command; menu extension points (`FUIMenus::Extend`); every edit goes through a command, so undo and agents see it.
3. **Background tasks:** `FUITask` with a progress notification, for imports, shader compiles and builds.
4. **Reflection (step 3):** a Details view built from `MPROPERTY` data, with categories, reset-to-default, the "differs from default" dot, clamps, read-only fields, vector fields with axis colors; asset and entity pickers.
5. **Editor widgets (step 6):** the viewport widget (a render target in a panel, with overlays), the navigation gizmo, the gizmo draw API, the striped tree view with columns and filters for the Outliner, document tabs for asset editors.
6. **Insights (own viewer):** frame graph, timeline tracks, timer tables and counters, built on the same widgets.

Each item gets its own section here when it is designed in detail, before large code.
