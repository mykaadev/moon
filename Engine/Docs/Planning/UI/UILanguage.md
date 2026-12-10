# UI language

The rules every editor screen follows. `UX.md` says what the editor does; this page says how it looks and reads. The StyleGuide board draws these rules.

It comes from the owner's review of the first UX boards (2026-12-09): "make the UI language more clear, remove bloat from menus and panels", "show exactly what we have", and no documents side by side. Every row below was checked against the running editor (the inventory of 2026-12-09) and against the tokens in `FUIStyles.h`.

## 0. Rules in one screen

1. **One primary action per area.** Everything else is quieter.
2. **One row of chrome per document.** Nothing on a pane repeats what the toolbar does.
3. **One name, one icon, one place per action.** A menu item lives in one menu.
4. **Icons for known tools, text for state and rare actions.** A tooltip names the action and its key.
5. **Graphite plus one accent.** The accent marks selection, focus and the primary action. Status colors only mean status. Asset colors only sit on type marks.
6. **No explaining inside the UI.** Explanations go in tooltips. Empty states say what to do, in one line.
7. **Hidden, not greyed.** An unbuilt feature has no item.

## 1. Layout of a document

### 1.1 Rows of chrome

From top to bottom, at Compact density. Chrome heights are on the 4 px grid; list rows keep the approved 22 px.

| Row | Height | Holds |
|---|---|---|
| Main bar | 32 px | Crescent and project name · menus · Play group (centre) · palette box · Build & Run |
| Tab row | 28 px | One tab per open document, and ▾ when they overflow |
| Document toolbar | 28 px | The document's tools, left to right (1.2). The only toolbar |
| Content | rest | The view, and the side column (Outliner over Details) |
| Bottom dock | 32 % | Content Browser · Output Log · Problems |
| Status bar | 24 px | State and tasks · latest message · problem counts |

That is three rows (88 px) above the picture. Today there are four (main bar, `Viewport` dock tab, document strip, toolbar), and five in a prefab (~140 px).

### 1.2 The main bar

| Place | Control | Form | Notes |
|---|---|---|---|
| Left | ☾ `Outpost` | icon + text | The project name. Click: nothing |
| Left | File · Edit · Entity · Window · Help | text | Section 3 |
| Centre | ▶ Play ▾ | icon + text | Green triangle: the run state. ▾ holds the play options |
| Centre | ⏸ ⏭ ■ | icon only | Shown only while playing |
| Right | ⌕ `Search or run…` `Ctrl K` | icon + text + key | The palette |
| Right | ⬡ `Build & Run` │ `Development ▾` | split button | The ▾ part shows the configuration and opens the Build menu (3.5) |

**Cut from the main bar:** Save (moves to the document toolbar), Insights (Window › Debug ▸), the `Development ▾` dropdown (now the split button's state), `Layout: Level design · modified` (gone), the separate Build menu (now behind ▾).

### 1.3 The tab row

- A tab is: kind icon in its type color · name · unsaved dot · × (only on the active or hovered tab).
- The name has no extension and no suffix. `3D · perspective`, `prefab · isolated` go.
- A read-only asset shows 🔒 after its name. A playing scene shows a green ▶ before it.
- No `+`. Ctrl P opens anything.
- The last open scene has no ×.

### 1.4 The document toolbar

One row, left to right. Groups are 12 px apart; controls in a group 2 px apart.

**Scene (and prefab):**

| # | Control | Form | Tooltip |
|---|---|---|---|
| 1 | Save | icon, with the unsaved dot | Save Outpost (Ctrl S) |
| 2 | Breadcrumb `Outpost › CrateStack` | text | Only while editing a prefab in place (section 2b) |
| 3 | Select · Move · Rotate · Scale | icons, segmented | Move (W) |
| 4 | `World ▾` | text | Axes and pivot (X switches) |
| 5 | `Grid 16 cm ▾` · `Angle 15° ▾` · `Scale 0.25 ▾` · `Surface` | text chips; accent text when on | Click toggles, ▾ picks a value |
| — | flexible space | | |
| 6 | `Perspective · Lit ▾` | text | The view menu of the active pane (1.5) |
| 7 | Show ▾ | eye icon | Show (helpers and debug views) |
| 8 | ⋯ | icon | Browse to Asset, Show References, Copy Path, Show in File Manager |

**Asset editors:** Save (editable kinds only) · the kind's own controls · flexible space · ⋯. A mesh has `Lit ▾` · `Collision` · `Bounds` · `LOD Auto ▾`. Texture and the generic kinds have only ⋯.

**Cut or moved from today's toolbars:**

| Today | Now | Why |
|---|---|---|
| Prefab row `Prefab Prefabs/CrateStack 7635a3fa-…` | Breadcrumb in the toolbar | The id is noise; the path is in ⋯ › Copy Path |
| Prefab `Browse` | ⋯ › Browse to Asset | Rare |
| Prefab `Collision` · `Pivot` | Show ▾ | They are helpers to show |
| Prefab `Simulate` | Later | Play plays the scene |
| `Lit Unlit Wireframe Lighting Complexity` pills | The view menu | Same as Show › View Mode |
| Second `Perspective ▾` bottom-left | Gone | Same menu twice in one view |
| Panes button | The view menu, Panes section | Used once per session |
| Snap icons `16` `15°` `0.25` | Text chips with units | A bare number has no unit |
| `right drag + WASD: fly …` hint | Shown until the first fly, then never | Help text |

### 1.5 Viewport panes

- **One pane (the default).** Nothing is drawn on the picture except the navigation gizmo (bottom-left). The toolbar's view control acts on it.
- **Several panes.** Each pane shows one faint label at its top-left corner: `Top · Wire`. The pane you last clicked is the **active pane**: a 1 px accent edge. The toolbar's view control and Show ▾ act on it. A click on a pane's label makes it active and opens the view menu there.
- No pane draws its own toolbar or pill row.
- **The view menu** (`Perspective · Lit ▾`):
  - VIEW: Perspective, 2D Plane. Keys on the right. The views along the axes come from the navigation disc and the number keys `7`, `1`, `3` (Ctrl for the opposite side); `5` is perspective.
  - MODE: Lit, Unlit, Wireframe, Lighting, Complexity, Optimization ▸.
  - CAMERA: Cameras ▸, Bookmarks ▸, Camera from View, Fly Speed, Field of View.
  - PANES: One, Two, Four.
- **Show ▾**: at most 10 helpers (Grid, Icons, Camera Frames, Bounds, Collision, Pivot, Sprites, Light Ranges), then Debug ▸ with a search field. One header per group, never repeated.
- **While playing:** an amber 1 px frame on the view, and an fps chip top-right. The "Playing in editor" pill and the Details warning go: the tab's ▶, the frame and the status chip already say it.

## 2a. Opening things

The owner's decision (2026-12-09): **no split and no side-by-side document groups, anywhere.**

- Opening an asset opens its editor as a **tab** in the main window or as a **window** (floating), as Settings › Editor › Editing › **Open asset editors in: Tab | Window** says. The default is Tab.
- Drag a tab out to make it a window. Drag a window's tab back onto the tab row to dock it. The tab menu has **Undock** or **Dock** for the same.
- A window holds one or more documents as tabs. A drop on a window adds a tab; there are no edge drop targets.
- Scenes are documents like any other: several can be open as tabs (or windows).
- The bottom dock and Settings are not documents and are never opened by the preference.
- Until separate OS windows exist (UX Later 1), a window floats inside the main window.

## 2b. Editing a prefab in place

The owner's decision (2026-12-09): an instance is edited **inside its scene**, with no other window.

| Step | What happens |
|---|---|
| Enter | Ctrl E, or double-click an instance in the viewport or the Outliner. The part under the cursor (or the selected child) stays selected |
| Toolbar | The breadcrumb `Outpost › CrateStack` appears after Save. `CrateStack` carries the unsaved dot |
| Viewport | The rest of the scene is dimmed to 35 % and cannot be picked. The prefab draws at the instance's place |
| Outliner | Shows only the prefab's tree, root pinned, in the prefab tone |
| Details | Shows prefab data. With nothing selected: the prefab and Used By |
| Undo | Ctrl Z undoes prefab edits only |
| Save | Ctrl S saves the prefab. Every instance updates; the toast gives the counts |
| Nested | Ctrl E on a nested instance goes one level deeper: `Outpost › CrateStack › Crate` |
| Leave | Esc, or a click on `Outpost` in the breadcrumb. With unsaved prefab edits the Save prompt asks first. The instance is selected again |
| Play | Not while editing: "Leave CrateStack first (Esc)" |

Opening a prefab from the Content Browser opens it in its own tab (or window, by the preference), alone on the preview grid. Nothing opens beside anything.

## 3. Menus

Every item is a command from the Jobs table (UX 3). Each command appears in one menu-bar menu; a context menu is the subset of the same commands that fit what was clicked. Keys come from the registry. Unbuilt commands have no item.

### 3.1 Menu bar: File · Edit · Entity · Window · Help

**File** (9)

| Item | Key |
|---|---|
| Open… | Ctrl P |
| New Scene | Ctrl N |
| — | |
| Save | Ctrl S |
| Save All | Ctrl Shift S |
| Revert to Saved | |
| — | |
| Import… | |
| — | |
| Close | Ctrl W |
| Close All | |
| — | |
| Quit | Ctrl Q |

**Edit** (12)

| Item | Key |
|---|---|
| Undo Move 3 Entities | Ctrl Z |
| Redo | Ctrl Y |
| Undo History… | Ctrl H |
| Repeat Last | Shift R |
| — | |
| Cut | Ctrl X |
| Copy | Ctrl C |
| Paste | Ctrl V |
| Duplicate | Ctrl D |
| Rename | F2 |
| Delete | Del |
| — | |
| Select ▸ | All Ctrl A · None Ctrl Shift A · Invert Ctrl I · — · Previous Ctrl Alt Z · Next Ctrl Alt Y |
| — | |
| Settings… | Ctrl , |

**Entity** (11)

| Item | Key |
|---|---|
| Add Component… | |
| — | |
| Edit CrateStack / Open Rover | Ctrl E |
| Browse to Asset | Ctrl B |
| Frame | F |
| — | |
| Group | Ctrl G |
| Ungroup | Ctrl Shift G |
| Move to Folder ▸ | |
| — | |
| Make Prefab… | Ctrl Alt P |
| Unpack | |
| — | |
| Visibility ▸ | Hide H · Isolate Shift H · Show All Alt H · Lock |
| Snap to Floor | End |

**Window** (8)

| Item | Key |
|---|---|
| Content Browser | Ctrl Space |
| Outliner | Alt 1 |
| Details | Alt 2 |
| Output Log | Alt 3 |
| Problems | Alt 4 |
| — | |
| Maximize Pane | F11 |
| — | |
| Debug ▸ | Stats · Insights · Console Variables · Input Monitor |
| Layout ▸ | Default · your layouts · — · Save Layout As… · Reset to Default |

**Help** (2): Documentation · About Moon.

### 3.2 Play ▾ (main bar)

Play in Viewport Alt P · Play from Here · — · Time Scale ▸ (0.1×, 0.25×, 0.5×, 1×, 2×). Simulate and Eject go to Later.

### 3.3 Build ▾ (the split part of Build & Run)

Build Ctrl Shift B · Cancel Build (only while building) · — · Debug / Development / Shipping (radio) · — · Restart Editor · Rebuild and Restart. Build & Run itself is the button (Ctrl F5).

### 3.4 Cut from the menu bar

| Item | Why |
|---|---|
| View menu (Compact, Comfortable, UI Scale ×3, Content Browser) | Settings › Appearance; Ctrl = / Ctrl − / Ctrl 0; Window › Content Browser |
| Tools menu (all five items) | Every item was a duplicate |
| Build menu | Behind Build & Run ▾ |
| File › Open Scene ▸, Save Scene as…, Set as Startup Scene | Ctrl P; Duplicate in the Content Browser; Settings › Startup Scene |
| Edit › Run a Command…, Tools › Run a Command…, Help › Keyboard Shortcuts | The palette box and Ctrl K; Keyboard Shortcuts is a Settings page |
| Edit › Project Settings…, Editor Preferences…, Window › Project Settings | One Settings… |
| Edit › History, Tools › History, Window › History | Undo History… |
| Entity › Create Entity | The Outliner's + and Place Here ▸ |
| Entity › Duplicate Entity, Delete Entities | Edit › Duplicate, Delete |
| Entity › Remove Component | The component's ⋯ |
| Window › Viewport, Scenes, World Settings, Commands, Instances, Asset Viewer, Stats, Input, Insights | Gone or in Debug ▸ (UX 3.3) |
| Window › Layouts: Level design, Debug, Minimal, Insights, the `engine` tags | One Default, plus your own |
| Help › Getting Started | Did nothing |
| Search the focused panel (Ctrl F) | The panel's search box; its tooltip shows the key |

### 3.5 The entity menu (Outliner and viewport, one builder)

Header, muted: `Habitat · Mesh`. No coordinates.

| Item | Key | When |
|---|---|---|
| Edit CrateStack / Open Rover | Ctrl E | On an instance / on an entity with an asset |
| Browse to Asset | Ctrl B | When it has an asset |
| Frame | F | |
| — | | |
| Rename | F2 | |
| Duplicate | Ctrl D | |
| Copy | Ctrl C | |
| Paste | Ctrl V | |
| Delete | Del | Error text color |
| — | | |
| Select Same ▸ | | Type · Asset · Prefab |
| Visibility ▸ | | Hide H · Isolate Shift H · Show All Alt H · Lock |
| Move to Folder ▸ | | |
| Make Prefab… | Ctrl Alt P | |
| Unpack | | On an instance |

The viewport adds Snap to Floor (End), and Pilot on a camera. Right-click on empty space: Place Here ▸ · Paste Here · Select All · Frame All. Right-click never changes the selection when it lands on empty ground.

**Cut:** Align to Grid, Reset Rotation (Details ↺), Group into Folder (Move to Folder ▸), Make Prefab from Selection (Make Prefab…), Focus on Selection and Focus in Viewport (Frame), Pilot Camera greyed on non-cameras, Camera from View and the bookmarks (the view menu), Paste as Child (palette only), Create Child ▸ (the Outliner's +), Prefab ▸ (Browse to Asset, Details' overrides), Show References on an entity (on the asset), Switch Off (Details' Active), the `At -1907, -1313` header.

### 3.6 Content Browser menus

| On | Items |
|---|---|
| An asset | Open Enter · Place in Scene · — · Rename F2 · Duplicate Ctrl D · Move To ▸ · Delete Del · — · Show References Alt Shift R · Replace References… · Select Users · — · Copy Path · Show in File Manager |
| A folder | New Folder Ctrl Shift N · Rename F2 · Delete Del · — · Show in File Manager |
| Empty space | New Folder Ctrl Shift N · Import… · Paste Ctrl V |

With several assets selected, only the items that work on all of them show. **Cut:** View Mesh and Edit Prefab (Open), Open in Default App (the document's ⋯), Reimport ×2 and Create ▸ (unbuilt: hidden), Copy GUID (palette `asset.copyid`), the `Crate.glb · Mesh` header.

### 3.7 Tab menu

Save Ctrl S · Close Ctrl W · Close Others · Close All · — · Undock / Dock · — · Browse to Asset Ctrl B · Copy Path. **Cut:** Split Right, Split Down, Ctrl \.

## 4. Panels

### 4.1 The header rule

- The dock tab carries the panel's name. There is no second title.
- One header row, 28 px: **search** (fills the width) · **one action** the panel owns · **⋯**. Nothing else.
- Filters live in the search: a funnel at the field's right end writes tokens. There is no chip row.
- A foot line is allowed for counts only, in faint text.
- Empty states are one line that says what to do.

### 4.2 What each panel keeps

| Panel | Header | Rows | Foot | ⋯ holds |
|---|---|---|---|---|
| Outliner | Search entities (funnel) · + ▾ (Entity, Folder) · ⋯ | eye · fold · type icon · name. Instance roots in the prefab tone | `65 entities · 1 selected` | Columns ▸, Collapse All, Expand All, New Pinned Copy |
| Details | Identity row: kind icon · name · Active · ⋯; then Search properties · + Add | Components with fold and ⋯; ↺ on changed values | — | Copy Id, Collapse All, Expand All, New Pinned Copy, Delete |
| Content Browser | ◀ ▶ · breadcrumb · Search (funnel) · + ▾ (New Folder, Import…) · ⋯ | Folder tree; tiles with name and colored type line | `35 items · 2 selected` | Tile Size ▸, New Pinned Copy |
| Output Log | Search · level toggle (⚠ 3, ✕ 1) · ⋯ | time · category · message | — | Clear, Copy All, Categories ▸ |
| Problems | Search · ⋯ | icon · message · location · source chip · Fix | — | Copy All |

### 4.3 Cut from panels

| Panel | Cut | Why |
|---|---|---|
| Outliner | `Edit world` badge; Type and Id columns; the `Label ▲` header row; the filter chip row; `0 unsaved` | Noise, or added back from Columns ▸ |
| Details | Id line, `edit world · in Base`, `How Fields Map ›`, `Changed`, `Delete Entity` button, × on components, `OTHER COMPONENTS` and C++ type names, the blue dot per field, the `Transform` column caption, the play warning | Five rows before the first value; one mark (↺) per state |
| Content Browser | Side pane, gear, folder counts, file extensions, `Select an asset to see…` | Facts go to the tooltip and the asset's editor |
| Output Log | `3 of 3 lines` | Noise |
| Problems | `✓ No problems: every reference points at something that exists.` | Becomes `No problems.` |
| Whole panels | Commands, History, Instances, Scenes, World Settings, Asset Viewer | UX 3.3 |

## 5. Icons

The icon font is Lucide, subset to `EUIIcon`. A board draws the same Lucide stroke SVG.

### 5.1 Where icons go

| Place | Form |
|---|---|
| Tools everyone knows: Play, Pause, Step, Stop, Select, Move, Rotate, Scale, Save, Show, ⋯, ×, search | Icon only, tooltip "Name (Key)" |
| State: Grid 16 cm, World, Perspective · Lit, Development | Text only |
| Rare actions: Build & Run, Import…, Make Prefab… | Text (an icon only on toolbar buttons) |
| Menu items | Text, key at the right. No icons in menus |
| Kind marks: tabs, tiles, Outliner rows, Details header | Icon in the type color |
| Status: problems, toasts, the status bar | Icon in the status color + text |
| Dropdown caret | The text glyph ▾, never ChevronDown |

### 5.2 Actions and their icon

| Meaning | `EUIIcon` | Icon only? |
|---|---|---|
| Play / Pause / Step / Stop | `Play` `Pause` `Step` `Stop` | Play has text; the rest icon only |
| Select / Move / Rotate / Scale tool | `Select` `Move` `Rotate` `Scale` | Yes |
| Save | `Save` | Yes |
| Build & Run | `Build` | No: text |
| Palette | `Search` | No: box text |
| Search field | `Search` | Yes |
| Filter (in a search field) | `Filter` | Yes |
| Add (+) | `Plus` | Yes |
| More (⋯) | `More` | Yes |
| Close, remove a chip | `Close` | Yes |
| Delete (dialog button) | `Delete` | No: text |
| Revert to default / prefab (↺) | `Reset` | Yes |
| Show ▾; visible entity | `Visible` | Yes |
| Hidden entity | `Hidden` | Yes |
| Locked entity; read-only asset | `Lock` | Yes |
| Show References; Used By | `Reference` | No: text in menus |
| Undo History | `History` | Text in menus |
| Copy (Copy Id, Copy Path) | `Copy` | Yes, beside a value |
| Tree fold | `ChevronRight` / `ChevronDown` | Yes |
| Settings | `Settings` | Text in menus |
| Console line | `Terminal` | Yes |
| Agent edit | `Agent` | Yes, with the agent tone |
| Error / warning / info / success | `Error` `Warning` `Info` `Success` | Icon + text |
| Scene, Prefab, Folder, Sprite and Texture, Sound, Flipbook, Font, Widget, Style, Data, Input map | `Scene` `Prefab` `Folder` `Sprite` `Sound` `Film` `Type` `LayoutPanel` `Palette` `Braces` `Gamepad` | Kind marks |
| Unknown kind | `File` | Kind mark |

### 5.3 Icons to add

Each needs a new font subset (Fonts/README) and an `EUIIcon` entry.

| New `EUIIcon` | Lucide glyph | For |
|---|---|---|
| `Mesh` | `box` (today's `Entity` glyph) | Mesh assets and mesh entities |
| `Entity` | `circle-dot` | An entity with no main component. Today `Entity` and a mesh look the same |
| `Camera` | `camera` | Camera entities; Pilot |
| `Light` | `lightbulb` | Point, spot and sky lights |
| `Sun` | `sun` | Directional light |
| `Terrain` | `mountain` | Terrain |
| `Back` | `chevron-left` | Content Browser Back; Forward uses `ChevronRight` |
| `Import` | `import` | The Content Browser's + ▾ › Import |

Same icon, same meaning: `ChevronRight` is a fold and Forward, both "go into"; the breadcrumb separator is the text `›`, not an icon.

## 6. Words

### 6.1 Glossary: one word per concept

| Say | Never | Meaning |
|---|---|---|
| Entity | Actor, Object, Node | A thing in a scene |
| Component | Feature, Module | Data on an entity |
| Behavior | Script, Logic | Code on an entity |
| Scene | Level, Map, World | A saved set of entities |
| Prefab | Blueprint, Template | A reusable set of entities |
| Instance | Copy, Link | A prefab placed in a scene |
| Folder | Group (in the Outliner) | Outliner-only grouping, no transform |
| Group | Folder (in the viewport) | A new parent entity |
| Asset | File, Resource | Anything in Content |
| Tab / Window | Document, Board, Panel | Where an asset's editor opens |
| Dock / Undock | Split, Float, Detach | Make a window a tab, or a tab a window |
| Open | View, Edit (from the browser) | Opens a tab or window |
| Edit (a prefab) | Open, Isolate | Edits a prefab in place |
| Frame | Focus, Zoom to | Moves the camera to the selection |
| Delete | Remove (entities, assets) | Removes from the scene or project |
| Remove | Delete (components, list elements) | Takes a part off |
| Duplicate | Copy (for clones) | Makes a copy in place |
| Copy / Paste | | The clipboard |
| Unsaved | Modified, Dirty, Changed | Not on disk yet (the blue dot) |
| Override / Revert / Apply / Unpack | Reset, Push, Break | Prefab instance values |
| Active | Enabled, Switch Off | An entity runs |
| Hidden / Locked | | Editor-only visibility and picking |
| Settings | Preferences, Project Settings | One window |
| Id | GUID | An object's identity |
| Show | View flags | What the view draws |
| Play / Pause / Step / Stop | Run, PIE | The game in the editor |

### 6.2 Labels

- Title Case for commands, menu items, buttons and section names: `Browse to Asset`.
- One or two words. A verb for actions, a noun for panels and state.
- `…` only when the item asks for more input before acting.
- Names never show a file extension or a folder path. Paths appear only in Copy Path and tooltips.
- Numbers show their unit and only the decimals they need: `16 cm`, `15°`, `−95°`.
- Counts are faint and come last: `65 entities · 1 selected`.

### 6.3 Tooltips

- The first line is the action and its key: `Move (W)`.
- An optional second line says why or what it affects, in one short sentence.
- A disabled control always has a tooltip with the reason: `Stop the game to delete entities.`
- Tooltips never repeat the label alone.

### 6.4 Empty states and messages

- One line, saying what to do: `Drop files here to import.` · `No match for "crat".` · `No problems.`
- Messages are sentences, with a period.
- No permanent help strips. The only hint is the first-fly hint in the viewport.

## 7. Visual tokens

From `FUIStyles.h` and `FUIStyle.h`. Compact is the default.

### 7.1 Color

| Role | Token | Value | Used for |
|---|---|---|---|
| Surfaces | `Chrome` · `Base` · `Panel` · `RowAlt` · `Raised` · `Section` · `PanelHeader` · `Field` | `#0C0E11` · `#111317` · `#181B21` · `#1C1F26` · `#1D2027` · `#20242C` · `#15181D` · `#0F1115` | Main bar, behind panels, panels, odd rows, menus, component headers, panel header, fields |
| Lines | `Line` · `LineSoft` · `PopupLine` | `#2B303A` · `#23272F` · `#353B47` | Edges, inner separators, menu border |
| Controls | `Control` · `ControlLine` · `ControlActive` · `Hover` | `#252932` · `#333944` · `#2A2F39` · `#262A33` | Secondary buttons, selected segment, hover |
| Text | `Text` · `TextMuted` · `TextFaint` · `TextQuiet` · `TextDim` · `TextCode` | `#E4E7EC` · `#A0A7B4` · `#858D9B` · `#6B7280` · `#4A505C` · `#C5CAD3` | Values · labels · hints and counts · notes · empty dash · mono |
| Accent | `Accent` · `OnAccent` | `#86A9F4` · `#0D1220` | Selection, focus, the primary action, the unsaved dot, a snap that is on |
| Status | `Ok` · `Warning` · `Error` | `#7DCB9A` · `#E6B061` · `#EE7D86` | Built / Play; warnings and playing; errors and Delete |
| Marks | `Prefab` · `Agent` · `Missing` · `AxisX/Y/Z` | `#8FD3E0` · `#C2B0F4` · `#C44FB5` · `#EE6B6B` `#7DCB7A` `#6E9BF5` | Instances, agent edits, missing assets, gizmo axes |

### 7.2 Size (Compact)

| Token | Value | Rule |
|---|---|---|
| `RowHeight` | 22 | Tree, table and property rows |
| Control height | 20 | One 14 px text line + `FramePadding` 3 × 2 |
| `WindowPadding` | 8, 6 | Panel edge to content |
| `FramePadding` | 6, 3 | Inside controls |
| `ItemSpacing` | 6, 4 | Between controls in a group |
| `GroupSpacing` | 10 | Between groups |
| `Rounding` | 3 | Buttons, fields, tabs |
| `TextSize` · `MonoSize` · `SmallSize` · `SectionSize` · `TitleSize` | 12 · 11 · 11 · 10 caps · 16 | Body · paths and logs · notes · section labels · dialog titles |

Spacing between things sits on the 4 px grid (4, 8, 12, 16). Padding inside a control may use 2 px steps.

### 7.3 Color and quiet (the owner, 2026-12-09)

The owner found the grey redesign "missing color" and noisier than the earlier boards, which "felt more work focused". So color stays where it tells the user what a thing is, and text stays few:

- **Kinds keep their color.** Every asset kind keeps the hue the editor already gives it (`FAssetThumbnails::GetTypeColor`, unchanged): Scene `#86A9F4`, Prefab `#8FD3E0`, Texture `#A9D18E`, Flipbook `#7FD1B9`, Sound `#C2A6F4`, Font `#C5CAD3`, Data `#E6B061`, Input `#F2A27E`, Widget `#E58AB5`, Style `#D9C27E`, Mesh `#9FB8D8`. It is used on the kind's icon, on its tile (the hue a sixth of the way from the panel's dark) and on its type line. Entity rows color their icon by the main component the same way (lights warm, cameras, meshes as their asset).
- **Folders are amber** (`Folder` `#E6B061`, its own token, the same value as the earlier boards): the most familiar mark in a content tool. It is not a warning; the Warning status keeps its own place (Problems, toasts) and never sits next to a folder.
- **Icons are colored by kind, never grey by default.** Plain entities and sprites are grey (`EntityOther`); a disabled or hidden thing uses `TextQuiet`.
- **Three text tiers, no more:** `Text` for names and values, `TextMuted` for labels, `TextFaint` for counts and hints. `TextQuiet` is for disabled and hidden things, `TextDim` only for the empty dash.
- **Play warning without a banner:** while playing, the scene's name in Details takes the play color and its tooltip, like the Play button's, says changes are gone when Play stops.
- **Fewer words:** no captions under rows, no second line under a name unless it is the type line of a tile, no explanation text inside panels (tooltips hold it), no counts that do not help a choice.
- Play's triangle is `Ok` and Stop's square is `Error`: the run state.
- **Entity icons by main component:** mesh and scatter `#9FB8D8` (the Mesh kind), prefab instance `#8FD3E0`, lights `#F2CC8F`, camera `#C2A6F4`, terrain `#A9D18E`, area `#F2A27E`, route `#7FD1B9` (not built: a route lives in a project, see R.104), sprites and any other entity `#C5CAD3`. The icon keeps its color when the row is selected, and a selected viewport badge keeps it too, with an accent ring around it. One `EEntityKind` (Prefab, Light, Camera, Terrain, Mesh, Area, Sprite, Entity) gives the icon, the color, the Outliner's Type column and its kind filter. The colors are style tokens: `Kind*` for asset kinds (`KindScene`, `KindMesh`…) and `EntityLight`, `EntityCamera`, `EntityTerrain`, `EntityArea`, `EntityOther` for entities.
- **Shared hues, on purpose for now:** asset kinds and entity kinds never share a panel row, so camera = Sound, terrain = Texture, area = Input stay. Two clashes do meet: Data = `Folder` (`#E6B061`) in the Content Browser, and lights = `FolderCurrent` (`#F2CC8F`); R.104 asks the board owner for new hues, along with a stronger Mesh hue (`#9FB8D8` reads grey on Outpost's tiles).
- **Material** (a kind once row 8.11 adds material assets): `#C8D86C`, lime, a hue no other kind uses.
- **Shader** (a kind with row 8.11): `#D48DE2`, orchid, tile `#372E41`. **Widget** `#E58AB5` also marks UI widgets in the UI Inspector, and its pick outline, so the accent stays for selection.
- **Tokens to add:** `Folder` `#E6B061` (current folder in the tree `#F2CC8F`), used by every folder icon.
- **Footers only while searching:** the Outliner and Content Browser show "15 of 65" or "8 results" while a search is active and nothing otherwise.
- **No move hint in the viewport:** the keys live in the view label's tooltip (UX row 1.10).
- **Fewer lines:** a line only under header rows, on splitters and at the folder tree's edge; nothing between a label and its value, under component headers or above footers.

### 7.4 Proposed size changes

| Change | Reason |
|---|---|
| `GroupSpacing` 10 → 12 | The only outer spacing off the 4 px grid |
| Add `ToolbarHeight` 28 and `TabRowHeight` 28 to `FUIMetrics` (Comfortable 32) | Chrome rows are sized by padding today and differ per screen; fixed heights line every document up |
| `Prefab` tone only for prefabs; commands, CLI chips and code use `TextCode` | One color, one meaning: today the palette's command chips look like prefab instances |
