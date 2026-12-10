# Editor UX

This page defines how the editor behaves: what opens where, what each panel shows, and what each key does. The look stays as the boards in `Canvas/` draw it: compact graphite and moonlight, alternating rows, and the blue dot for unsaved work. This page changes behaviour and structure, and the boards listed in the build plan change with it. `UILanguage.md` holds the visual rules every screen follows: the rows of chrome, every menu item, panel headers, icons, words and tokens.

It comes from using the editor on Outpost (65 entities, 6 prefabs, 35 assets) and on Sandbox, from nine area studies, and from three contrarian reviews (power user, simplicity, engineering). Section 9 records the owner's decisions, and section 10 answers every review point.

## 1. Principles

1. **Form follows function.** Every element must do a job someone can name. Anything without one goes: an empty panel, a label that repeats another, a dead button, a greyed item for an unbuilt feature.
2. **One way per job, one name everywhere.** Each job has one command, with one title, one key and one menu. The Jobs table (section 3) is the single list of them. A second key is allowed only for a platform habit, such as Ctrl Y beside Ctrl Shift Z.
3. **A thing's panels live with the thing.** A document carries its own toolbar, view and side panels inside its tab. No panel shows data from a document other than the one it sits in.
4. **Power through a few rules applied everywhere.**
   - Everything can be done from the keyboard.
   - Any number of documents can be open.
   - Every edit applies to the whole selection, for entities and for assets alike.
   - Every command can be scripted.
   - Nothing is lost on a tab switch, a Play, a stray key, a file operation, a crash or a restart.
5. **Solid before wide.** The core comes first: documents, one selection, one command system, autosave. A feature that is not built is hidden, not greyed.

## 2. The model

Three ideas carry the editor: **documents**, **one selection per document**, and **one command system**. Every panel, menu and key in sections 3 to 6 follows from them.

### 2.1 Documents

**What a document is.** A document is anything you open to work on: a scene, a prefab, a mesh, a texture, a sound, a data asset, an input map, a flipbook, a font, a widget or a style. Settings are not a document (2.7).

**Kinds.** Each kind declares whether it can be edited. If it can, it has an undo history and an unsaved state.

| Kind | Editable | Toolbar after Save · Browse to Asset | View | Side column |
|---|---|---|---|---|
| Scene | yes | Q/W/E/R · World ▾ (axes and pivot) · snap chips (Grid 16 cm ▾, Angle 15° ▾, Scale 0.25 ▾, Surface) · then on the right the view control `Perspective · Lit ▾` (view, mode, camera, panes) · Show ▾ | Viewport, one pane by default. With several panes, each shows only a corner label and the toolbar acts on the active pane (5.4) | Outliner (45%) over Details. With nothing selected, Details shows the scene: name, counts, World Settings, Physics 2D, Physics 3D |
| Prefab | yes | Same as Scene. Opened from the Content Browser it is its own tab; edited from an instance it stays inside the scene's tab with the breadcrumb `Outpost › CrateStack` (5.5) | Viewport | Outliner (root pinned) over Details. With nothing selected, Details shows the prefab and **Used By**: instances with override counts |
| Data asset | yes | none | none | Details at full height, over the reflected struct |
| Input map | yes (Phase 6) | none | Contexts and actions | Details of the selected action or binding |
| Mesh | read-only until import settings exist | Lit / Wireframe · Collision · Bounds · LOD Auto/0/1/2 | 3D preview in a fixed preview environment (its own sun and sky). F frames, and orbit works as in the viewport | Details: Asset, Geometry, LODs, Materials, Collision, Warnings, Used By. A section appears only when it has data |
| Texture, Sound, everything else | read-only | ⋯ only (Sound adds Play (Space) and Loop) | The image, the waveform, or the kind icon | The same generic Details: identity, facts, Used By |

The generic asset document comes first: a preview, plus SDetailsView over the asset's data, plus the shared toolbar. Every kind starts as that document. A kind gets its own toolbar only once it has a job that needs one.

The shared toolbar is the same on every kind: one row. On the left: Save (editable kinds only). On the right, ⋯ holds Browse to Asset, Show References, Copy Path, Show in File Manager and Open in Default App. Nothing on a pane repeats a toolbar control.

**The frame.**

```
┌ menu bar + main toolbar (32 px) ───────────────────────────────────────────┐
├ tab row (28 px): [◆ Outpost ●][◆ HangarBay][◇ CrateStack][▣ Rock02]      ▾ ┤
├ document toolbar (28 px), the active document's only one ──────────────────┤
│ ┌ view ─────────────────────────────────────────────────────┬──────────┐   │
│ │                                                           │ Outliner │   │
│ │                                                           │ Details  │   │
│ └───────────────────────────────────────────────────────────┴──────────┘   │
├ bottom dock, full width (32%): Content Browser · Output Log · Problems ────┤
├ status bar (24 px) ────────────────────────────────────────────────────────┤
          ┌ window: [▣ Rock07] ─────────┐   an asset editor opened as a
          │ toolbar · preview · Details │   floating window (preference
          └─────────────────────────────┘   or Undock)
```

- **A document is a tab that holds its whole editor:** toolbar, view and side column. Switching tabs swaps all three together, so the frame cannot show three different "current things" at once.
- **No split, ever.** The document area has one tab row. There are no edge drop targets, no Split Right or Split Down, and no two documents side by side in the main window (owner decision 6).
- **Tab or window.** An asset editor opens as a tab in the main window, or as a floating window, as Settings › Editor › Editing › **Open asset editors in: Tab | Window** says (default Tab). Drag a tab out to make it a window; drag a window's tab onto the tab row, or use Dock in the tab menu, to make it a tab again. A drop on a window adds a tab to that window.
- **The active document** is the one whose tab was clicked last. Document-scope keys and Ctrl Z act on it.
- **The active scene** is the active document if it is a scene, otherwise the scene whose tab was active last. Play runs it (5.4).
- **Windows.** Until separate OS windows exist (Later, size XL), a window floats inside the main window. Each window holds its documents' whole editors: toolbar, view and side column.
- **The side column.** It keeps the width saved for its kind. Drag the splitter to resize it. Double-click the splitter to collapse it, and again to restore it.
- **The bottom dock** is global and the same for every document.

**Opening.**
- **Enter or double-click** on an asset opens its document as a tab or a window, by the preference. If the asset is already open, its tab or window comes to the front. Any number of documents can be open, one per asset.
- **Space** in the Content Browser shows the selected asset in the **preview tab**: one reusable tab whose name is in italics. While that tab is open, it follows the browser's selection, so arrow keys step through the assets in it. Double-clicking its tab, pressing Enter, or editing in it turns it into a normal tab.
- **Enter on several assets:**
  - Editable assets of the same kind open one **multi-asset document** ("3 Data Assets"). It uses the same Details, "—" for mixed values and one undo step per edit. Ctrl S saves them all.
  - Anything else opens one tab per asset.
- **Ctrl E on an entity** opens its asset. On a prefab instance (and on a double-click of one) it edits the prefab **in place**, inside the same scene tab, with the same child selected (5.5). Nothing opens beside the scene.
- **Scenes.** Any number of scenes can be open, like any other kind. Each scene document has its own edit world, selection and undo history. Opening a scene adds a tab (or a window); it never replaces another one.

**Closing.**
- ×, middle-click or Ctrl W closes a tab.
- If the document has unsaved changes, the Save prompt (5.7) asks first.
- The last open scene has no ×, so Play always has a scene. Ctrl W and Close All skip it, and the status bar says why. To swap it, open the other scene, then close this one.
- During Play, the playing scene's tab cannot be closed. Stop first.

**Switching.**
- Click a tab.
- Ctrl Tab goes to the previous document; press it again to go back.
- Ctrl P lists the open documents first, so it reaches any of them.
- When tabs overflow a row, a ▾ lists them all.

**Tab menu.** The same menu for every tab: Save · Close · Close Others · Close All — Undock (or Dock, in a window) — Browse to Asset · Copy Path.

**What a document keeps.**
- its selection and selection ring (2.2);
- its undo history;
- its unsaved state;
- the panes, and the camera, view mode and Show flags of each;
- whether a prefab is being edited in place, and its breadcrumb;
- hidden and locked entities;
- Outliner and Details folds and scroll;
- the Outliner's search and columns.

Switching away and back restores all of it exactly.

**Session.** Every launch restores the last session:
- the open documents, and which are tabs and which are windows (with their places);
- which document was active;
- each document's camera and selection;
- the pinned panel copies.

If there is no session, the editor opens the startup scene.

**Cost.**
- Only document windows that are visible render.
- Background documents don't tick and don't rebuild their Outliner.
- Each open scene keeps its edit world in memory. GPU instance scenes are kept only for the 4 most recently used documents.
- `show documents` shows how many are open, how many are rendering, and the memory of each open world.

### 2.2 One selection per document

- **What a selection is.** An ordered set of entity ids (or folder paths). The last item is the **primary**: it gets the gizmo, it is what gets revealed, and it heads Details.
- **One way to change it.** Only the select commands change it. Each change raises the selection's serial number and records the source: Viewport, Outliner, Details, Command, Browser or Problems. Panels compare the serial each frame; there are no callbacks.
- **Nothing clears it by accident.**
  - Switching tabs, Play and Stop, undo, and opening documents all keep it. Stop restores the selection from before Play.
  - You clear it on purpose: Esc when nothing else is open for it to close or leave (2.4), a click on empty space, or Select None (Ctrl Shift A). Previous Selection (Ctrl Alt Z) brings it back.
- **The selection ring.** Each document keeps its last 20 selections. Previous Selection (Ctrl Alt Z) and Next Selection (Ctrl Alt Y) step through them, so a hand-built selection of 40 lights is never more than a key away.
- **Undo.** Selecting on its own is not an undo step. Each undo record stores the selection before and after the change, and undo puts it back, so Ctrl Z shows you what it changed.
- **Reveal.**
  - When the selection changes other than by a click on the Outliner's rows, the Outliner unfolds the primary's parents once and scrolls it to the middle if it is off-screen. If it is already visible, the list does not move. The Outliner's own + and menu commands reveal what they made. A selected folder is revealed the same way.
  - Reveal fires only on a change, so the user can scroll away freely. Clicking again what is already selected is no change and does not scroll back.
  - While a search or filter flattens the list, nothing unfolds, and Collapse All and Expand All are unavailable.
- **Assets have their own selection.** The Content Browser's selection is a set of assets, separate from the entity selection. Selecting an asset never changes Details. "Use Selected" on asset fields reads it.
- **One routine to go somewhere.** `Reveal(location)` is the only "go there" in the editor. A location is a document plus entity plus property path, or an asset, or a file and line.
  - For an entity, it activates the tab, selects the entity, reveals it in the Outliner, and scrolls Details to the property and flashes it.
  - For an asset, it opens the asset's document.
  - Problems, Show References, Used By and Output Log links all call it.

### 2.3 One command system

- **Discrete actions are commands.** Every button, menu item, palette row and key runs a registered command.
- **Continuous edits are not.** A scrub or a gizmo drag writes inside one open transaction and records its command line when it ends.
- **Closing with an open transaction.** If a document closes while a transaction is open, that transaction is cancelled first. This fixes the abort at `MTransactions.cpp:17`.
- **A command has** an id, a title, a scope, a description, one key (2.4), typed inputs that default to the selection, and `CanRun`, which returns a reason rather than a bool ("Stop the game to delete entities").
- **The same rules for every input:**
  - The first required input can be given by position: `scene.open ManyLights`, `asset.open Crate`.
  - Each value type has one input name: `--asset` (any asset kind), `--entity`, `--doc`.
  - One resolver reads every value. It accepts an id, a Content path with or without its extension, or a unique name. When a name is ambiguous, the error lists the matches. The rule that a prefab must be named by its folder goes.
  - Usage text and error messages come from the schema, so they cannot name an input that does not exist.
- **Which document a command acts on.**
  - `--doc=<asset>` picks the document.
  - When a person runs a command, the default is the active document.
  - When a script or agent runs one and more than one document is open, a missing `--doc` is an error.
- **Commands that would ask a question** take `--unsaved=save|discard|ask`. People get `ask`. An `-Exec` run without the input fails with a clear message instead of waiting on a dialog.
- **Repeat Last** (Shift R) runs the last discrete command again on the current selection.
- **Undo History** (Ctrl H) can copy selected rows as command lines (Copy as Commands). Together with Repeat Last, that is the macro system.
- **Menus are built from commands.** A context menu is the subset of commands that apply to what was clicked. It comes from one of the shared builders: one entity menu, one asset menu, one tab menu.
- **Key text comes from the registry.** No key text is ever written by hand.

### 2.4 Focus and keys

- **Only a click moves focus.** A click, an Alt number key, Ctrl Space, or a Reveal decides which panel is focused. The mouse wheel and hovering never do. The focused panel's tab gets a 2 px accent underline.
- **Where a key goes.** A key goes to the first of these that takes it:
  1. A modal dialog or popup takes every key.
  2. A text field that has the keyboard keeps its typing and editing keys. Every key with Ctrl or Alt, and every F key, still runs, so Ctrl S works while you type in a number field.
  3. The focused panel takes the shared verbs and applies them to its own selection: F2, Del, Ctrl D, Ctrl C/X/V, Ctrl A, Ctrl F, Enter.
  4. The active document takes its own keys: Q/W/E/R, X, F, End, H, [ and ].
  5. Global commands get the rest.
- **Scopes.** Each key is bound once per scope. While the game plays and holds the keyboard, only Play commands listen. The fly camera is a scope that owns WASD while the right mouse button is held. Scopes replace `HoldShortcuts`. ImGui's own keyboard navigation stays off, so arrow keys reach only the panel.
- **Hover keys, a closed list.** These act on whatever is under the mouse; nothing else does:
  - the wheel, which scrolls or zooms;
  - F11, which maximizes the pane;
  - Ctrl C and Ctrl V over a property row.
- **Ctrl Z and Ctrl Y act on the active document,** whatever panel has focus, with one exception: while the Content Browser has focus, they undo and redo its file operations, which have their own history (5.1). Ctrl Z in a document still undoes the document.
- **Edit menu titles name the target:** "Undo Move 3 Entities", "Undo Rename Crate (asset)", "Rename Habitat (entity)".
- **Esc does one thing per press, the first of these that applies:**
  1. it cancels a drag, or typing in a field;
  2. it closes a popup;
  3. it clears the focused search;
  4. it stops piloting a camera;
  5. it leaves prefab editing, one breadcrumb level up (5.5);
  6. only when none of those applies, it clears the selection: the assets' while the Content Browser has focus, otherwise the active document's. Ctrl Alt Z brings an entity selection back.

  While the game has the keyboard, Esc stops Play and does nothing else.
- **Only the user changes what is in front.** Opening documents, selecting and running commands never bring another dock's tab to the front and never take focus.

### 2.5 Copy and paste

- **Copying entities** writes text to the OS clipboard: the serialized entities with their asset ids. Paste works in another tab, in a second editor process, or in a bug report.
- **Paste** puts entities at their copied location. Paste Here, in the viewport menu, puts them under the cursor.
- **Dragging Outliner rows** onto a Content Browser folder runs Make Prefab… in that folder.

### 2.6 Pinned copies of panels

- **One rule for every panel.** The ⋯ menu of any panel has **New Pinned Copy**. It opens a floating copy that stays pinned to what the panel showed:
  - Details stays on its objects;
  - the Outliner stays on its search;
  - the Content Browser stays on its folder.
- **How many and where.** Any number of copies can be open. They are saved in the layout and in the session.
- **What it replaces:** Details' 🔒 Lock, Window › New Details and "Open in New Details".
- **When the document goes.** A pinned copy of a document's panel closes with its document.

### 2.7 Settings are one window

- **One window, one key.** Settings (Ctrl ,) is a single floating window that holds both project and editor settings. It is not a document: it has no selection, no undo and no unsaved state, and it must not cover the scene you are tuning.
- **One search** covers everything in it. Each row carries a scope chip:
  - **Project:** shared, saved in `Config/Project.toml`;
  - **Editor:** yours, saved per user.
- **Saving.** A change applies and saves at once. The footer names the file it was saved to.
- **Keyboard Shortcuts** is a page inside Settings.

## 3. Jobs

This is the spine of the editor. Each job has exactly one command, title, key and menu home. Context menus and the palette show the same command under the same title. A job that is missing here does not exist.

| Job | Command | Key | Menu | Board |
|---|---|---|---|---|
| **Documents** | | | | |
| Open a document by name | `file.open` | Ctrl P | File › Open… | Commands |
| Open the selected asset as a tab or a window (the preference) | `asset.open` | Enter / double-click | asset menu | Assets |
| Open an entity's asset; on a prefab instance, edit the prefab in place | `entity.edit` | Ctrl E; double-click an instance | Entity, entity menu | PrefabEditor3D |
| Leave prefab editing | `prefab.leave` | Esc (2.4); the breadcrumb | the toolbar breadcrumb | PrefabEditor3D |
| Preview an asset without a new tab | `asset.preview` | Space (browser) | asset menu | Assets |
| New scene | `scene.new` | Ctrl N | File | Main |
| Save / Save All | `file.save` / `file.saveall` | Ctrl S / Ctrl Shift S | File (the toolbar's Save is the same command) | Main |
| Revert to Saved | `file.revert` | — | File | Main |
| Close the document (never the last open scene) / Close All | `doc.close` / `doc.closeall` | Ctrl W, middle-click / — | File, tab menu | Main |
| Previous document | `doc.previous` | Ctrl Tab | — | Main |
| Undock a tab into a window / Dock a window as a tab | `doc.undock` / `doc.dock` | — (drag the tab) | tab menu | PanelsLayouts |
| Import | `asset.import` | — (drop files) | File › Import… | Assets |
| New Folder | `content.newfolder` | Ctrl Shift N (browser) | asset menu | Assets |
| Move To ▸ | `asset.move` | — (drag to a folder) | asset menu | Assets |
| Quit | `file.quit` | Ctrl Q | File | Main |
| **Finding** | | | | |
| Find anything (commands, assets, entities, settings, panels) | `palette.open` | Ctrl K | the toolbar box | Commands |
| Browse to Asset | `content.browse` | Ctrl B | Entity, entity menu, tab menu, ⌕ on asset fields, the document's ⋯ | Assets |
| Show or hide the Content Browser | `content.toggle` | Ctrl Space | Window | PanelsLayouts |
| Focus Outliner, Details, Output Log, Problems | `panel.show` | Alt 1, Alt 2, Alt 3, Alt 4 | Window | PanelsLayouts |
| Search the focused panel | `panel.find` | Ctrl F | — (each panel's search box) | — |
| Show References | `asset.references` | Alt Shift R | asset menu | Assets |
| Replace References… | `asset.replace` | — | asset menu | Assets |
| Next / previous problem | `problems.next` | F4 / Shift F4 | — | Main |
| Maximize the pane under the mouse | `view.maximize` | F11 | Window | PanelsLayouts |
| Frame the selection (everything if none) | `view.frame` | F | Entity, entity menu | Editor3D |
| **Selecting** | | | | |
| Select All / None / Invert | `select.all` / `select.none` / `select.invert` | Ctrl A / Ctrl Shift A, Esc last (2.4) / Ctrl I | Edit › Select ▸ | ContextMenus |
| Select Same ▸ Type, Asset, Prefab | `select.same` | — | entity menu | ContextMenus |
| Select Users of <asset> | `select.users` | — | asset menu | Assets |
| Previous / Next Selection | `select.previous` / `select.next` | Ctrl Alt Z / Ctrl Alt Y | Edit › Select ▸ | — |
| **Editing** | | | | |
| Undo / Redo (the file operations while the Content Browser has focus) | `edit.undo` / `edit.redo` | Ctrl Z / Ctrl Y, Ctrl Shift Z | Edit | — |
| Undo History | `edit.history` | Ctrl H | Edit | Commands |
| Repeat Last | `edit.repeat` | Shift R | Edit | — |
| Rename, Duplicate, Delete | `edit.rename` / `edit.duplicate` / `edit.delete` | F2 / Ctrl D / Del | Edit | ContextMenus |
| Cut, Copy, Paste | `edit.cut` / `edit.copy` / `edit.paste` | Ctrl X / Ctrl C / Ctrl V | Edit | ContextMenus |
| Add Component | `component.add` | — | Entity (Details' + Add) | Inspector |
| Group / Ungroup | `entity.group` / `entity.ungroup` | Ctrl G / Ctrl Shift G | Entity | ContextMenus |
| Move to Folder ▸ | `entity.folder` | — | Entity | ContextMenus |
| Make Prefab… | `prefab.make` | Ctrl Alt P | Entity | PrefabEditor3D |
| Unpack | `prefab.unpack` | — | Entity | Inspector |
| Hide / Isolate / Show All / Lock | `entity.hide` / `entity.isolate` / `entity.showall` / `entity.lock` | H / Shift H / Alt H / — | Entity › Visibility ▸ | ContextMenus |
| Snap to Floor | `entity.floor` | End | Entity | — |
| Select, Move, Rotate, Scale tool | `tool.set` | Q / W / E / R | document toolbar | Editor3D |
| World / Local axes | `tool.space` | X | document toolbar | Editor3D |
| Grid step down / up | `snap.step` | [ / ] | document toolbar | Editor3D |
| New Pinned Copy of a panel | `panel.pin` | — | the panel's ⋯ | Inspector |
| **Play and build** | | | | |
| Play the active scene / Stop | `play.start` / `play.stop` | Alt P / Esc (while the game has the keyboard) | the toolbar | Main |
| Pause / Step | `play.pause` / `play.step` | Pause / — | the toolbar | Main |
| Build & Run / Build / Cancel Build | `build.run` / `build.build` / `build.cancel` | Ctrl F5 / Ctrl Shift B / — | the Build & Run button and its ▾ | Main |
| Build configuration (Debug, Development, Shipping) | `build.config` | — | Build & Run ▾ | Main |
| Restart Editor / Rebuild and Restart | `editor.restart` | — | Build & Run ▾ | Main |
| **Settings** | | | | |
| Settings (Keyboard Shortcuts is a page in it) | `settings.open` | Ctrl , | Edit | ProjectSettings |
| UI scale | `ui.scale` | Ctrl = / Ctrl − / Ctrl 0 | — | — |

### 3.1 Menus and toolbar

`UILanguage.md` section 3 lists every menu item by item, with its key and the cut list. In short:

- The menu bar reads **File · Edit · Entity · Window · Help**. Every menu is the Menu column of the Jobs table, filtered, at most about 12 items, and each command sits in one menu.
- **Window** lists the panels with their keys, plus Debug ▸ (Stats, Insights, Console Variables, Input Monitor) and Layout ▸.
- **Help** holds Documentation and About. About shows the compiler and the configuration.
- There is no View, Tools or Build menu. Build lives behind Build & Run ▾.

**Layout ▸** holds:
- **Default**, the one preset;
- your saved layouts;
- Save Layout As…;
- Reset to Default.

The arrangement saves itself per project and user. The word "modified" appears nowhere, and switching layout never closes documents.

**The main toolbar** is one 32 px row.
- On the left: the crescent, the project name, and the menus.
- In the centre: Play ▾; Pause/Step and Stop only while playing.
- On the right: the palette box ("Search or run… Ctrl K"), then the split button **Build & Run │ Development ▾**. Its ▾ shows the configuration and holds Build, Cancel Build, the configurations, Restart Editor and Rebuild and Restart.
- Save is not here: it is the first control of each document's toolbar, so a document in a window saves the same way.

### 3.2 Default layout and status bar

At 1600×900:
- The document area takes the full width above the bottom dock.
- One tab row and one document toolbar sit above the view: three rows of chrome, 88 px, instead of today's four or five.
- The scene's side column is 380 px, with the Outliner at 45%. That is about 16 rows instead of today's 7.
- The bottom dock runs full width at 32% of the height, with the Content Browser in front. That is about 30 tiles in view.
- **Ctrl Space** shows and focuses the Content Browser. If it is already showing and focused, Ctrl Space hides the whole bottom dock and gives its height to the documents.
- F11 over the Content Browser maximizes it for heavy browsing.

**The status bar shows three things:**
- **Left: state and tasks.** A state chip appears only when the editor is not idle: Playing, Paused, Building 42%, Build failed. Tasks show as `◔ Importing 2/6 ✕`, or as "3 tasks", which opens a list.
- **Centre: the latest message.** It fades after 10 s.
- **Right: problem counts.** "✕ 1 ⚠ 3", hidden at 0. A click opens Problems.

The selection count lives in the Outliner's foot: "65 entities (21,394 generated) · 4 selected".

### 3.3 Deleted or merged

| Today | After | Why |
|---|---|---|
| "Viewport" dock tab, prefab strip, Asset Viewer and Project Settings as dock tabs | Documents in the document area | Two tab systems for one idea |
| Global Asset Viewer panel, `asset.view` | The asset's own document, opened by `asset.open` | One asset at a time, and it borrowed the scene's Details and view mode |
| Shared right column showing the scene's Outliner and Details whatever is open | Each document's own side column | Three regions showed three different "current things" |
| Content Browser side column | Facts move to the asset's document and the tile tooltip; verbs to keys and the menu | A permanent 270 px column, empty until you click |
| Instances bottom tab | The prefab's Used By, and the instance's Overrides ▾ | Prefab-only, yet open for every document |
| World Settings tab | Details with nothing selected | It is the document's own settings |
| Scenes tab, the Open Scene list, the modal scene list, File › Open Recent, Ctrl O, the strip "+" | Ctrl P (open and recent documents come first) | Six routes to one job |
| One scene at a time; the scene tab without × | Any number of scenes; only the last open scene has no × | A scene is a document like any other |
| Commands panel; History panel | The Undo History popup (Ctrl H) with Copy as Commands; failures go to the Output Log at Warning | Three logs for two jobs |
| Tools and View menus; Edit › Find | Window › Debug ▸; UI scale keys; each panel's search box | Duplicates |
| Build-failed modal; the "changed on disk" toast | Problems rows, plus one toast with [Show] | Lasting state belongs in a list |
| Outliner Id and Type columns, "Edit world" badge, filter chip row | Columns added from the header menu; a play strip only while playing; search tokens | Noise |
| Details: Id line, "edit world · in …", "How Fields Map ›", the Delete button, × on component headers, "OTHER COMPONENTS", struct type text, the blue dot per field, Modified filter, 🔒 Lock | ⋯ menus, one ↺ mark, New Pinned Copy | Five header rows before the first property; two marks for one meaning |
| Viewport: second view menu, segmented mode bar, panes button, permanent hint, pilot strip and toast, play stats box, digit-key bookmarks, G, F8 Eject | One view control in the document toolbar (`Perspective · Lit ▾`, acting on the active pane); a corner label per pane only when there are several; the hint shows until the first fly; an fps chip; bookmarks in the view control | One thing named three ways; a pill row per pane was a second toolbar |
| Split groups, Split Right / Split Down, Ctrl \, two documents side by side | Tabs, or floating windows by the Open asset editors in preference | Owner decision 6: parallel editors are bad UX |
| The prefab opened as its own tab from an instance, on an empty grid | Editing in place inside the scene, with the breadcrumb (5.5) | Owner decision 7: the instance's place is the context |
| Build menu; the `Development ▾` dropdown; Save in the main bar | Build & Run │ Development ▾; Save first in each document toolbar | One control per job |
| Prefab Simulate and Alt S | Later | Play always plays the active scene |
| Per-type double-click (a texture places itself, a sound plays) | Double-click always opens | One rule |
| Greyed placeholder items (Create ▸ ×3, Reimport ×2…) | Hidden until built | Dead ends |
| Layout presets Default, Minimal, Insights | One Default, plus F11 and saved layouts | Near-duplicates |
| Project Settings and Editor Preferences as two places | One Settings window with scope chips | You had to know the scope before you could search |
| ` opening the console in the editor | The palette runs console lines; games keep the overlay | Two boxes for one job |
| Status bar selection, "unsaved" count, branch, hover hints | Outliner foot, tab dots, nothing | Repeats |
| Selection verbs Parent, Children, Descendants, Folder Contents, References, All Instances | Arrow keys in the Outliner; search tokens; Select Same ▸ | Two systems for one job |

## 4. Workflows

Each workflow gives exact steps in the new design. "Scene" means Outpost. The tag says which phase must pass it as its exit test (section 8).

**4.1 Find what you clicked in the viewport** (P1 reveal, P4 picking)
1. Click the comms dish. Comms Dish, the outermost group, is selected. Click again to select Mount, one level down. A double-click picks the exact part under the cursor.
2. The Outliner unfolds Base and scrolls Comms Dish to the middle. Details shows it.
3. Up and Down in the Outliner walk its siblings; F frames each one.

**4.2 Compare three meshes** (P2)
1. In the Content Browser, Meshes: click Rock01, Ctrl click Rock02 and Rock03, then press Enter. Three tabs open (three windows, if Open asset editors in is Window).
2. Click Collision in Rock01's toolbar. Press Ctrl Tab to flip between Rock01 and Rock02; each keeps its camera, Collision state and Details scroll, so the LODs sections line up.
3. To see one next to the scene, drag Rock03's tab out: it becomes a window you can place anywhere. Drag it back onto the tab row to dock it. The Outpost tab keeps its camera and selection throughout.

**4.3 Swap an asset across the project** (P4, P5)
1. In the Outliner, press Ctrl F, type `a:Crate`, then Enter. All 12 users are selected, and the tree stays visible, faint around the matches.
2. In Details › Static Mesh › Mesh, click ▾, type `barr` and press Enter. One undo step: "Set Mesh on 12 entities".
3. For every other scene and prefab, choose Crate's asset menu › Replace References…. Pick Barrel. The dialog lists every user, grouped by file. Apply.
   - In each open document, the change becomes one undo step, and that document is now unsaved.
   - Files that are not open are rewritten. Their old copies go to `Saved/Backup/`.
   - A toast reads "Replaced in 4 files".

**4.4 Rename an asset used in five scenes** (P4)
1. Press Ctrl P, type `crate`, then Ctrl B. Commands act on the highlighted row, so the Content Browser selects Crate and scrolls to it.
2. Press F2, type `CargoCrate`, then Enter. References are by id, so nothing breaks. Every tab, field and tile shows the new name at once.

**4.5 Change 40 lights, and find the odd one** (P4, P5)
1. In the Outliner, type `t:Light` and press Enter. All 40 are selected.
2. Open the Outliner header menu › Add Column › Intensity. Click the column to sort it. The one light at 10× sits at the top.
3. Details shows the components all 40 share. Intensity shows "—". Type `*1.5` and press Enter: each light scales its own value, as one undo step.
4. Refine the search to `t:Light c:SpotLight`, press Enter, and untick Cast Shadows.

**4.6 Place 20 props on the ground** (P5)
1. Turn on the Surface chip.
2. Drag Rock01 from the Content Browser into the viewport. The ghost rests on the ground and snaps to the grid. Drop it; the new rock is selected.
3. Press Ctrl D, then drag. The copy follows the surface. Repeat until there are 20.
4. Type `a:Rock01` and press Enter, then End. Every rock snaps to the floor, as one step.
5. In Details › Rotation Z, type `+15`. Each rock turns by 15° from its own angle.

**4.7 Go from an entity to its asset and back** (P1, P2)
1. Select Parked Rover and press Ctrl B. The Content Browser shows Meshes with Rover selected and scrolled into view.
2. Press Ctrl E. The Rover document opens, with its own preview and Details. The scene's Details are not shown.
3. In Rover's Details › Used By (P4), click Parked Rover. The Outpost tab comes back with it selected.

**4.8 Change a prefab from one of its instances** (P5)
1. Select Cargo At The Pad, or any of its children, and press Ctrl E (or double-click it).
2. You stay in the Outpost tab. The toolbar shows the breadcrumb `Outpost › CrateStack`. The rest of Outpost dims and cannot be picked; the Outliner shows only CrateStack's tree, with the same child selected; Details shows the prefab's data.
3. Edit, then press Ctrl S. CrateStack is saved and every instance updates. The toast reads "Saved CrateStack · 3 instances updated, 1 kept its overrides". Outpost's own undo history is untouched.
4. Press Esc (or click `Outpost` in the breadcrumb). The scene comes back with Cargo At The Pad selected. Had the prefab edits been unsaved, the Save prompt would have asked first.

**4.9 Review and revert overrides** (P5)
1. Select an instance. The Details instance line reads `◇ CrateStack ›  2 overrides ▾`.
2. Open the list. It shows `Static Mesh.Tint  #FFF → #F80` and `Collider 3D.Size  1100 → 1200`. Revert one, Apply the other, or use Revert All.
3. In the grid, each override has its ↺ drawn in the prefab tone. Click ↺ to revert that one field.

**4.10 Lift and spread 12 rocks exactly** (P5)
1. Box-drag over the rocks. Shift adds to the selection; Ctrl removes from it.
2. In Location Z, type `+50` and press Enter. Each rock rises 50 cm from its own height.
3. In Rotation, X, Y and Z each show "—" only where the values differ. Type `90` in Z and press Enter. Only Z is set, on all 12.
4. Press Ctrl Z twice. Both steps are undone, and the rocks stay selected.

**4.11 Make a prefab from a selection** (P5)
1. Select Habitat, Airlock and Hatch, then drag them onto the Content Browser's Prefabs folder (or press Ctrl Alt P).
2. The dialog fills in the name `Habitat` and the folder `Prefabs`, and says "3 entities go under a new root at their centre". Press Enter.
3. The three are replaced by one instance. Every child keeps its id.

**4.12 Work across eight documents, keyboard only** (P4)
- To open a document, press Ctrl P, type part of its name, then press Enter.
- To go back to the document you were in, press Ctrl Tab.
- To reach any other open document, press Ctrl P; open documents are listed first.
- To close the current document, press Ctrl W.
- To save everything, press Ctrl Shift S.
- To show the Content Browser, press Ctrl Space. Press it again to hide it.
- To focus the active document's Outliner, press Alt 1.

**4.13 Quit, crash, come back** (P2)
1. Quit with Outpost and CrateStack (edited in place) unsaved. One dialog lists both, ticked: Save Selected (Enter), Don't Save, Cancel.
2. After a crash, the next start says "Moon closed unexpectedly at 22:41. Unsaved work was kept." It lists the autosaved documents.
3. Restore reopens the session's tabs and applies the kept work as one undoable step. The documents stay unsaved until you save them.

**4.14 Fix every problem after an import** (P6)
1. Drop six `.glb` files on the Content Browser. The status bar shows `◔ Importing 2/6`. When the import finishes, a toast reads "Imported 6 · 2 warnings [Show]".
2. Press F4. The Rock07 document opens with its Warnings section flashed.
3. Press F4 again. This one is a broken reference in Outpost: Outpost's tab comes to the front, the entity is selected, and Details flashes its Mesh field. Pick a replacement. The status bar now reads ✕ 0 ⚠ 0.

**4.15 Find a setting, then rebind a key** (P6)
1. Press Ctrl K, type `vsync`, then Enter. Settings opens scrolled to VSync (Project), with the row flashed.
2. On the Keyboard Shortcuts page, click the key cell of Browse to Asset and press Ctrl Shift F. The page answers "Ctrl Shift F is free".

**4.16 Get a lost selection back** (P2)
1. Ctrl click 40 lights one by one.
2. Click empty space, or press Esc, by mistake.
3. Press Ctrl Alt Z. The 40 lights are selected again.

**4.17 Turn manual work into a script** (P5)
1. Press Ctrl H. Select the last three rows and choose Copy as Commands. The clipboard holds:
   `select --doc=Outpost Light Mast A; property.set --doc=Outpost "Point Light.Intensity" --op=mul 1.5; …`
2. The same lines run unchanged through `-Exec`, the palette, or an agent.
3. To repeat the last command on a new selection, press Shift R.

**4.18 Work in two scenes, play one** (P3)
1. With Outpost open, press Ctrl P, type `hangar`, then Enter. HangarBay opens in a new tab. Outpost keeps its camera, selection and undo history.
2. Press Ctrl Tab to go back to Outpost and again to HangarBay. Each tab keeps its own Outliner, Details, camera and selection.
3. In HangarBay, press Alt P. HangarBay plays, and its tab reads "HangarBay · Playing". Outpost stays open and paused; you can look at it and select in it, but not edit it until Stop.
4. Stop. HangarBay gets back its camera and selection from before Play. Ctrl Z in Outpost undoes only Outpost's edits.
5. Press Ctrl W on Outpost. HangarBay is now the last open scene, so its tab has no ×.

**4.19 Reorganize content, then take it back** (P4)
1. In the Content Browser, select Crate and press F2. Type `Barrel`, which already exists there: the field turns red and reads "Barrel already exists in Props". Enter does nothing. Type `CargoCrate` and press Enter.
2. In Meshes, select Rock01, Rock02 and Rock03. Press Ctrl Shift N, name the folder `Rocks`, then drag the three onto it. Outpost's rocks still draw: references are by id.
3. Select Rock01 and press Del. The dialog lists its 20 users in Outpost. Choose Delete Anyway. Rock01 goes to the project trash, and Outpost's rocks show a missing mesh.
4. With the Content Browser focused, press Ctrl Z four times. Edit › Undo reads, in turn, "Undo Delete Rock01 (asset)", "Undo Move 3 Assets to Rocks", "Undo New Folder Rocks" and "Undo Rename Crate → CargoCrate". Every rock draws again. Clicking into Outpost and pressing Ctrl Z still undoes Outpost's own edits.
5. Kill the editor in the middle of moving 200 assets. The next start reads "Moving 200 assets was interrupted and has been rolled back. No file was lost." Every asset is where it was before the move.

## 5. Areas in detail

### 5.1 Content Browser

- **Layout.**
  - Two columns: the folder tree, then the items. The items are the folder's direct children: subfolders first as folder tiles, then assets by name.
  - Tiles are virtualized.
  - The footer reads "35 items · 2 selected".
- **Names.**
  - The base name without its extension. One `Display(asset)` helper serves tiles, tabs, fields, menus, dialogs and toasts.
  - Names wrap to two lines before they are cut.
  - The type line is drawn in the type's colour, so "Crate" the mesh and "Crate" the prefab stay apart.
- **Navigation.**
  - Back and Forward: ◀ ▶, Alt Left and Alt Right, or mouse buttons 4 and 5. They also step back through Browse to Asset jumps.
  - Backspace goes to the parent folder.
  - Breadcrumb segments go to their folder.
- **Search** (Ctrl F).
  - It searches the shown folder and everything under it. Each result shows its folder in faint text.
  - It uses the Outliner's token language: `t:Mesh`, `is:unused`, `is:unsaved`.
  - Filter ▾ only writes tokens.
- **Tooltip.** A large thumbnail, the Content path, the key facts ("1,892 tris · 3 LODs · 1 collision shape"), Used by N, and the modified date.
- **Keys while it has focus.**
  - Enter opens. Space previews. F2 renames inline. Ctrl D duplicates. Del deletes.
  - Ctrl Shift N makes a new folder. Alt Shift R shows references.
  - Ctrl A, the arrow keys, and Shift and Ctrl clicks select.
- **Menus** (item by item in `UILanguage.md` 3.6).
  - On an asset: Open · Place in Scene — Rename · Duplicate · Move To ▸ · Delete — Show References · Replace References… · Select Users — Copy Path · Show in File Manager. With several assets selected, only the items that work on all of them show.
  - On a folder: New Folder · Rename · Delete — Show in File Manager. On empty space: New Folder · Import… · Paste.
- **Header.** One row: ◀ ▶ · breadcrumb · Search (with the filter funnel) · + ▾ (New Folder, Import…) · ⋯. No side pane, no gear, no folder counts.
- **Drag.** A drag carries a list of assets. The target outlines and says what letting go will do.
  - Drop on the viewport to place.
  - Drop on an asset field to assign.
  - Drop on a folder to move ("Move 3 assets to Props"). Hold Ctrl to copy instead.
  - Drop OS files to import them into the shown folder.
- **File operations are safe and undoable.** Rename, move, duplicate, delete, new folder and import each run as one asset operation.
  - **Checked first.** An invalid name (empty, a reserved character or name, a trailing dot or space, too long) or a clash with a name in the target folder, case ignored, is refused before anything changes. An inline rename turns red with the reason, and Enter does nothing.
  - **All or nothing.** Each operation writes its plan to a journal in `Saved/Operations/` first, and copies before it removes. If any step fails, the whole operation rolls back: there is never a half-moved folder. After a crash, the next start rolls back an unfinished operation from its journal and says so. No file is ever lost.
  - **References stay intact.** References are by id, so a rename or move breaks nothing. An asset moves with every file that belongs to it. Anything that stores a Content path, such as the Startup Scene setting, the session, pinned browser copies and Back history, is fixed up in the same operation. Open documents show the new name at once. A duplicate gets a new id.
  - **Delete** opens a modal that lists each asset's users as clickable rows. Its buttons are Delete, which becomes Delete Anyway when references would break, and Cancel. An open asset's tab closes first, through the Save prompt. The files move to the project trash, `Saved/Trash/`, and the toast "Deleted Crate [Restore]" stays for 10 s. The trash keeps files for 30 days.
  - **Undo.** While the Content Browser has focus, Ctrl Z and Ctrl Y undo and redo these operations. They have their own asset history, separate from every document's, which lasts the session. Undoing an import or a duplicate moves the new files to the trash. An undo is checked and run all or nothing like any operation: if a name has been taken since, it is refused with the reason.
  - **Titles.** The Undo History (Ctrl H) lists the operations with titles that name the target: "Rename Crate → CargoCrate", "Move 3 Assets to Props", "Delete Rock01 (asset)", "Import 6 Files".
  - **Long operations** show as a task. Cancel rolls the whole operation back.
- **The references index.** It lives in the asset registry, as `FindUsers` and `FindUses`.
  - It is built in the background, with progress shown as a task.
  - It is kept current on save and by the file watcher, and it is never on the open path.
  - Used By, `is:unused`, the delete dialog, Replace References and Problems all read it.

### 5.2 Outliner and selection

- **Header.** One row: Search ("Search entities", Ctrl F) with the filter funnel at its right end (it writes tokens), + (create; its ▾ adds a folder), and ⋯. No badge, no chip row, no column header until a column is added.
  - While playing, nothing extra: the tab's ▶, the amber frame and the status chip say it.
  - While a prefab is edited in place, the tree is the prefab's, root pinned.
- **Rows.**
  - **Columns.** The eye, then the label. The header menu adds any property path as a column: Intensity, Cast Shadows, Location.Z.
    - Columns sort and are read-only. You edit through Details with the selection.
    - The column set is saved per document.
  - **Type icons.** The icon comes from the main component. Each component type declares an icon, a priority and a display name. The Outliner, the Details header, `t:` and `c:` search, and the palette all read that one declaration.
  - **Prefabs.** Instance roots use the prefab tone. Children added to an instance get a "+".
  - **State.** Inactive rows are faint italic. Hidden rows are faint.
  - **Order.** Names sort naturally.
  - **Generated entities.** A generator row reads "21,394 generated". Generated entities never get rows of their own.
- **Mouse.**
  - Click, Ctrl click and Shift click (a range) select.
  - Double-click edits a prefab instance in place (5.5), frames any other entity, and folds or unfolds a folder.
  - Drag a row onto another row to reparent it; it keeps its world transform. Drop it on a folder to move it there, or on empty space to unparent it.
  - Click the eye to hide; Ctrl click the eye to isolate. The lock appears on hover.
- **Keys.**
  - Up and Down select; hold Shift to extend.
  - Left folds the row or goes to its parent. Right unfolds the row or goes to its first child.
  - F frames. F2 renames, folders included.
  - In the search box, Enter selects every match and Down moves into the list.
- **Search.**
  - Words match in any order. Results keep the tree, with parents that only lead to a match drawn faint.
  - Tokens are combined with AND:
    - `t:` type, `c:` component, `a:` asset, `p:` prefab, `id:`;
    - `is:hidden`, `is:locked`, `is:unsaved`, `is:problem`, `is:prefab`, `is:inactive`.
  - If the primary is filtered out, the foot says so and offers Show.
- **Select Same ▸ Type / Asset / Prefab** writes the matching token into the search and selects the results. Using the menu teaches the token language.
- **Viewport picking.**
  - A click picks the outermost prefab instance or group. A second click drills one level down. A double-click picks the exact part; on a prefab instance it edits the prefab in place with that part selected (5.5).
  - Shift adds, Ctrl toggles. A click on empty space clears the selection.
  - A left-drag from empty space box-selects. It takes entities whose bounds' centre falls inside the box; "touching" would grab the terrain on every drag.
  - A hover outline shows what a click will pick. Hidden and locked entities are never picked.
- **Visibility.**
  - Hidden and locked state is kept per document, by entity id, in a per-user file outside the scene, so it never reaches the game.
  - "Active" is the only name for switching an entity off.
- **One entity menu** for the Outliner and the viewport (item by item in `UILanguage.md` 3.5):
  - "Name · Type"
  - Edit <prefab> or Open <asset> (Ctrl E) · Browse to Asset · Frame
  - Rename · Duplicate · Copy · Paste · Delete
  - Select Same ▸ · Visibility ▸ · Move to Folder ▸ · Make Prefab… · Unpack

  The viewport adds Snap to Floor and, on cameras, Pilot. Right-clicking empty space shows Place Here ▸ · Paste Here · Select All · Frame All, and never selects the ground first.

### 5.3 Details

One widget, SDetailsView, edits properties everywhere: scene and prefab Details, every asset document, multi-asset documents and Settings.

- **Header.**
  - Row 1: kind icon · name · Active · ⋯. The ⋯ menu holds Copy Id, Collapse All / Expand All, New Pinned Copy and Delete.
  - While playing, Details shows no warning line: the tab, the frame and the status chip already say it.
  - Row 2: Search · + Add.
- **Instances** add one line: `◇ CrateStack ›  2 overrides ▾`.
  - The list shows `path  old → new`, with Revert and Apply on each row, and Revert All / Apply All at the bottom.
  - "CrateStack ›" edits the prefab in place (5.5).
- **Several selected.** The header shows name chips; a click narrows to that entity. A line names the components only some of them have.
- **Nothing selected.** Details shows the document itself (2.1).
- **One mark: ↺.**
  - It means the value differs here and a click reverts it. On an instance it compares against the prefab and is drawn in the prefab tone; elsewhere it compares against the default.
  - Its column keeps its width, so fields never jump.
  - A placed entity's root Transform is never marked.
  - Unsaved state shows only on tabs, tiles and rows.
- **Numbers.**
  - Drag to scrub: Shift for fine steps, Ctrl to snap to the step. A click starts typing.
  - Enter commits as one undo step, Esc cancels, and Tab moves X → Y → Z. Up and Down step the value; Shift steps ×10.
  - A leading `+`, `-`, `*` or `/` applies to each object's own value.
  - Values show only the decimals they need, never "-0.00", with their unit (cm, °, lux).
  - Scale has a 🔗 toggle for uniform scaling.
- **Several selected, per axis.**
  - A mixed axis shows "—".
  - An edit writes only the axis you touched; `property.set` takes axis paths and `--op=set|add|mul|div`.
- **Asset fields.** `[thumbnail] Name ▾ · ⌕ Browse to Asset · ⇠ Use Selected`.
  - ▾ opens a picker with the search focused: Recent first, then matches of the field's type, then None.
  - Ctrl click opens the asset. Alt click clears the field.
  - A missing asset shows red.
  - Entity fields work the same way.
- **Components.**
  - Click the header to fold it. Folds are remembered per type.
  - The ⋯ menu holds Reset, Copy, Paste Values, Move Up / Move Down and Remove.
  - Single-member structs are flattened.
  - A property whose condition is a bool greys out, with a tooltip saying why. One whose condition is an enum hides.
  - List elements are named by their content.
  - + Add opens a grouped, searchable popover; Enter adds the top match.
- **Values.**
  - Hover a row and press Ctrl C or Ctrl V.
  - Right-click works on the whole label cell; today a right-click on the label opens nothing.
- **Search.** It matches properties, components and categories, and it stays across selection changes.

### 5.4 Viewport

What a pane shows belongs to that pane, but its controls live once, in the document toolbar. No pane draws a toolbar or a pill row of its own.

- **Panes.** One pane by default: nothing on the picture but the navigation gizmo. With two or four panes (the view control's Panes section), each pane shows one faint corner label, such as `Top · Wire`. The pane clicked last is the **active pane**, with a 1 px accent edge. A click on a corner label makes that pane active and opens the view control there.
- **Each pane keeps its own view, mode and Show flags.** Those flags live in the pane's render frame, not in a global session state, so a mode set in one view never leaks into another.
- **The view control** (`Perspective · Lit ▾`, right side of the toolbar) acts on the active pane:
  - **View:** the eight views and the 2D plane, with their keys;
  - **Mode:** Lit, Unlit, Wireframe, Lighting, Complexity, Optimization ▸;
  - **Camera:** Cameras ▸, where picking one pilots it; Bookmarks ▸ (Save Bookmark, then the list); Camera from View; fly speed; field of view;
  - **Panes:** One, Two, Four.
- **Show ▾** (eye icon, beside it) acts on the active pane: at most 10 helpers, then Debug ▸ with a search field.
- **Document toolbar**, left to right (`UILanguage.md` 1.4):
  - Save, with the unsaved dot.
  - While a prefab is edited in place, the breadcrumb `Outpost › CrateStack`.
  - Q, W, E and R pick the tool.
  - World ▾: X switches World/Local. The pivot is each entity's own, the selection centre, or the active entity.
  - Snap chips: Grid 16 cm ▾, Angle 15° ▾, Scale 0.25 ▾, Surface.
    - Click a chip to toggle it; its ▾ picks a value.
    - [ and ] step the grid, and the grid draws at the snap step.
    - Hold Ctrl during a drag to flip snapping.
  - On the right: the view control, Show ▾ and ⋯.
- **Gizmo.**
  - While dragging, it shows a guide line along the axis, a ghost at the start, and a pill by the cursor ("X +128 cm").
  - Esc or a right-click cancels the drag. One drag is one undo step.
  - An axis within about 15° of the view direction fades out and cannot be grabbed.
  - Typed values live only in Details.
- **Camera.**
  - Right-drag with WASD flies; the wheel changes the fly speed while flying.
  - Alt-drag orbits. Middle-drag pans. The wheel zooms toward the cursor.
  - F frames the selection, or everything when nothing is selected.
  - The numpad keys run the view commands.
  - A one-line hint shows the fly keys until the first fly, then never again.
- **Place.**
  - Drag from the Content Browser. The ghost rests on the surface and snaps to the grid, and the pill reads "Place Crate".
  - Use Place Here ▸ in the right-click menu.
  - Place in Scene in the asset menu drops at the ground under the active pane's centre.
- **Play.**
  - Play always plays the active scene (2.1), in a play world of its own, and its tab comes to the front. `play.start --doc=HangarBay` names another one.
  - While playing, the edit chips are disabled, the tab shows a green ▶ and the view an amber 1 px frame. An fps chip sits top-right and never covers the game's HUD. There is no banner.
  - The other scene tabs and windows stay open and paused: they don't tick, and they can be viewed and selected but not edited until Stop. A scene opened during Play opens the same way.
  - Play does not start while a prefab is edited in place: "Leave CrateStack first (Esc)".
  - Stop restores the camera and selection from before Play.

### 5.5 Prefabs and scenes

- **References.** Prefabs and scenes are referenced by asset id, and the one resolver accepts `HangarBay` anywhere.
- **Folder, Group, Prefab** are three things with one name each:
  - **Folder:** Outliner only. No transform, and not in the game. Use Move to Folder ▸.
  - **Group:** a new parent entity at the selection's centre.
  - **Prefab:** the reusable asset.
- **Make Prefab…**
  - It takes one or more roots.
  - It asks for a name and a folder.
  - Children keep their ids.
- **Unpack** is one command, and it is undoable.
- **Propagation is a rebase.**
  - Saving a prefab updates its instances in other open documents. This happens outside their undo histories and does not mark them unsaved by itself. The toast gives the counts.
  - Only the edit in the prefab document can be undone.
  - Apply on an instance writes the prefab, then rebases the instance the same way.
- **Editing in place** (owner decision 7). Ctrl E, or a double-click on an instance in the viewport or the Outliner, edits the prefab inside the same scene tab. Nothing opens beside the scene.
  - The toolbar shows the breadcrumb `Outpost › CrateStack`; `CrateStack` carries the unsaved dot.
  - The rest of the scene is dimmed and cannot be picked. The prefab draws at the instance's place.
  - The Outliner shows only the prefab's tree, root pinned. Details shows prefab data; with nothing selected, the prefab and Used By.
  - Edits go to the prefab's own undo history. Ctrl S saves the prefab and updates every instance.
  - Ctrl E on a nested instance goes one level deeper: `Outpost › CrateStack › Crate`.
  - Esc or a click on a breadcrumb segment goes back up. If the prefab has unsaved edits, the Save prompt (5.7) asks first. The instance is selected again.
  - Play is off while editing in place.
- **The prefab's own tab.** Opening a prefab from the Content Browser (Enter, double-click) opens it alone on the preview grid, as a tab or a window by the preference.
- **Both ways:**
  - There is no World Settings and no Play.
  - The GUID is under ⋯ › Copy Id.
  - If the prefab's file changes on disk while it has unsaved edits, it shows "Changed on disk: Reload / Keep Mine".
- **Startup scene.** It is set in Settings › Project › Startup Scene. The startup scene's tile reads "Scene · Startup".

### 5.6 Palette and keymap

- **The palette is one box,** opened with Ctrl K.
  - Prefixes narrow the search: `>` commands, `/` documents and assets, `@` entities in the active document.
  - Ctrl P is the same box with `/` already typed.
  - Settings and panels match without a prefix.
- **Rows** are one line, 24 px high. Each row shows:
  - an icon;
  - the name, with the matched letters lit;
  - its context, in faint text;
  - a key chip.

  Ids are hidden.
- **With an empty query,** the palette lists open documents first, then recent ones.
- **Ranking** puts word starts first, then recency, then the focused panel's commands. A command that cannot run sinks to the bottom and shows its reason.
- **Enter** does the obvious thing:
  - runs a command;
  - opens an asset;
  - selects and frames an entity;
  - jumps to a setting;
  - shows a panel.
- **Any command key** acts on the highlighted row. Ctrl B on an asset row is Browse to Asset.
- **Console lines.** A line that parses as a console command, such as `show wireframe`, runs as typed. Completion comes from the command schema. With the box empty, Up recalls history.
- **Keyboard Shortcuts** (a Settings page):
  - It lists every command, grouped by scope, and you can search it by name.
  - Click a key cell and press the new keys.
  - A clash within a scope is answered inline: "Ctrl D is used by Duplicate (Content Browser). [Replace] [Cancel]". A clash is never saved.
  - Each row has a reset arrow.

### 5.7 Saving, history, problems, feedback

- **Saving.**
  - Ctrl S saves the active document. Ctrl Shift S saves all of them.
  - Revert to Saved is one undoable step.
- **The Save prompt.** One prompt serves every path: closing a tab or window, leaving a prefab edited in place, deleting an open asset, Quit, the main window's ×, and both restart commands.
  - It lists the affected documents with checkboxes.
  - Its buttons are Save Selected (Enter), Don't Save, and Cancel.
  - Scripts answer it with `--unsaved=`.
  - Restart no longer refuses with "Save first".
- **Autosave.**
  - It runs every 2 minutes, after 2 s of idle with nothing being dragged.
  - It always runs before Play, Build & Run and Restart.
  - It writes only the documents that changed, to `Saved/Autosave/`.
  - `Saved/Editor.lock` detects a crash, and the next start offers recovery (4.13).
- **Undo History** (Ctrl H) is a popup over the active document's history, or over the asset history while the Content Browser has focus (5.1).
  - Each row shows its source (You, Console or Agent), a title that names the target, and its age.
  - A "saved" line marks the state on disk.
  - Click a row to jump to it. Select rows and choose Copy as Commands to copy them.
  - During Play, document Undo is disabled and says why.
- **Problems** shows the current state, not a stream of events. It collects:
  - broken references in open documents;
  - asset import warnings, missing sources, and changed-on-disk conflicts;
  - build errors, as file:line;
  - errors from the last Play, deduplicated;
  - project problems.

  Each row shows a location, a source chip, and Fix when a fix exists. A click reveals the location; a double-click also frames it, or opens the code at that line. F4 steps through the rows.
- **Output Log.**
  - The raw stream, filtered by level and category.
  - It clears on Play.
  - Failed commands log at Warning.
- **Toasts.**
  - They report only results you can't see in place.
  - At most 3 show at once, and hovering pauses them.
  - Info toasts last 4 s. Errors stay until closed.
  - Each toast has at most one action.
- **Tasks.** One task model (a title, progress and cancel) covers build, import, file operations, cook, thumbnails, shader compiles, the references index, terrain, autosave and scene load.
  - Tasks show in the status bar.
  - A task that runs longer than 2 s also gets a progress toast.

### 5.8 Settings

- **Sections.**
  - **Project:** General, Startup Scene, Input, Physics, Audio, Rendering (with Scatter), and Advanced (Logging and Debug, folded).
  - **Editor:** Appearance (Density, UI Scale), Navigation (Fly Speed), Editing (Open asset editors in: Tab | Window, Restore Session, Autosave Interval), and Keyboard Shortcuts. The build configuration is picked in Build & Run ▾ and saved as state.
- **Each row** shows a human label, a one-line description, the control, and the scope chip.
  - ↺ appears when the value differs from its default.
  - A Linux chip appears only when an override applies.
  - The ⋯ menu holds Reset, Override for Linux, and Copy Setting Name.
- **Search** has focus when the window opens. It matches labels, descriptions and setting names, and groups the results by section.
- **Filtering.** Modified shows only changed rows.
- **Esc** clears the search; a second Esc closes the window.
- **The palette** deep-links to a row and flashes it.
- **Declarations.** Each setting declares a section, label, description, and a scope: Project, Editor or State.
  - State covers widths, folds, chips, panes, Show flags and the last folder.
  - State is saved, but it is never listed.

## 6. Scale budgets

The `EditorScale` bench lives in Sandbox. It has two parts:
- a scene with 10,000 entities in 50 folders;
- a content set with 5,000 assets in 200 folders.

Every target below ships with its `show` view and a line in `Reference/Performance.md`.

| Case | Target | View |
|---|---|---|
| Outliner, idle, 10,000 entities | < 0.3 ms per frame | `show outliner` (rows drawn / total) |
| Outliner search keystroke | < 10 ms | `show outliner` |
| Details, idle, 10,000 selected | < 2 ms per frame | `show details` (shared components, rows drawn) |
| Set a value on 10,000 selected; undo it | < 50 ms each | `show details` |
| Content Browser folder switch, 5,000 assets | < 5 ms; tiles virtualized | `show content` (tiles drawn / total, thumbnail queue) |
| Palette keystroke over 5,000 assets and 10,000 entities | < 10 ms | `show palette` |
| References index | cold build in the background, then incremental; never on the open path | the task in the status bar |
| Eight open documents, three of them scenes | only visible ones render; at most 4 GPU scenes kept | `show documents` (open, rendering, memory per world) |
| Move a folder of 500 assets; undo it | < 2 s each, shown as a task; no reference changes | the task in the status bar |

## 7. Boards to add or change in `Canvas/`

| Board | Change |
|---|---|
| Main | The menu bar File · Edit · Entity · Window · Help, item by item per `UILanguage.md`; a main toolbar without Save, Insights or layout text, with Build & Run │ Development ▾; three rows of chrome; the three-part status bar |
| PanelsLayouts | The document area with one tab row and self-contained documents; an asset editor undocked into a floating window; the full-width bottom dock; one preset; the Window menu |
| AssetDocument (new) | The generic shell; the mesh variant with its 3D preview; sections only when they have data |
| Editor3D | The scene document with its own side column, one toolbar (snap chips with values, the view control, Show ▾), corner labels only with several panes, the first-fly hint; on the navigation disc, a click on the ringed current ball looks from the opposite side (its tooltip names that view), and the keys tooltip per view: `Right-drag + WASD: fly · Alt-drag: orbit · Wheel: zoom` in perspective, `Right-drag: pan · Alt-drag: orbit · Wheel: zoom` along an axis, `Right-drag or Alt-drag: pan · Wheel: zoom` on the 2D plane (built in UX 1.10) |
| ContextMenus | Entity menu, empty-space menu, asset, folder and empty Content Browser menus, tab menu with Undock; item by item per `UILanguage.md` 3.5–3.7; keys on every item |
| Inspector | Two-row header, instance line with the overrides list, the single ↺ mark, the asset field and picker, multi-select "—", the Add popover, nothing selected = the document, a pinned copy |
| Assets | Two columns, folder tiles, tooltip, References popover, Replace References dialog, delete dialog with the Restore toast, a refused rename, the asset Undo History, names without extensions |
| PrefabEditor3D | Editing in place inside the scene tab: breadcrumb, dimmed scene, the prefab's tree only, prefab Details, Used By with override counts; the prefab's own tab from the Content Browser; no GUID, no Simulate, nothing side by side |
| Commands | The one-box palette with prefixes, the Undo History popup with Copy as Commands, the Keyboard Shortcuts page |
| ProjectSettings | The one Settings window: scope chips, sections by job, descriptions |
| WidgetLibrary | Save prompt, recovery dialog, the interrupted-operation notice, toasts with an action, progress toasts, the task list |
| StyleGuide | The UI language: rows of chrome, one primary per area, icon or text, panel header rule, words, tokens |

## 8. Build plan

Each row gives its effort (S/M/L/XL) and the screens it touches. **Each phase's exit test is its workflows from section 4, replayed by `-Exec`/`-Click` scripts with screenshots, Phases 4 and 5 at `EditorScale` size.** Comparing screenshots against the boards comes after that test, not instead of it.

### Phase 1: the owner's fixes, no architecture

These are small changes to today's code that ship first.

| Row | What | Effort | Screens |
|---|---|---|---|
| 1.1 | `Display(asset)` and `Resolve(text)` for every asset kind. No extensions anywhere. Names wrap; the type line is coloured. The first input is positional; usage and errors come from the schema, which fixes the wrong `--name` hint | M | Content Browser, Details, tabs, console |
| 1.2 | Outliner reveal: on a selection change from anywhere else, unfold and scroll to the primary. Build the cached flat row model now, so virtualization reuses it | M | Outliner |
| 1.3 | Double-click and Enter always open. The per-type double-click goes | S | Content Browser |
| 1.4 | Browse to Asset: ⌕ on asset fields, Ctrl B, in the entity menu; the browser selects, scrolls and records a Back step. Build & Run moves to Ctrl F5 | S | Details, Content Browser |
| 1.5 | The Asset Viewer draws its own facts column, and Details stops showing the scene while it is in front. The preview uses a fixed environment | S | Asset Viewer |
| 1.6 | Opening anything never changes another dock's front tab and never marks the layout modified | S | all |
| 1.7 | The transaction abort fix: a history destroyed with an open transaction cancels it | S | Viewport |
| 1.8 | Delete the Commands panel. Outliner Id and Type columns off | S | Outliner, bottom dock |
| 1.9 | Declutter by the cut lists of `UILanguage.md`: the menu bar File · Edit · Entity · Window · Help with each item once; one way per action (palette, delete, create, Insights, history, configuration); no developer internals on screen (GUIDs, How Fields Map, C++ class names, the palette's JSON schema, the Outliner Id column); one Perspective control; empty panels say what to do in one line; the layout label stops changing the title bar | M | Main, menus, Details, Outliner, palette, viewport |
| 1.10 | The navigation disc sets the view (owner, 2026-12-09): a click on an axis ball looks along it in orthographic; dragging the disc orbits freely and returns to perspective; any orbit from an orthographic view returns to perspective. The view menu loses its Top, Bottom, Left, Right, Front and Back list. The balls light on hover with the view's name as a tooltip. The move hint under the viewport ("right drag + WASD: fly...") goes; the keys live in the view label's tooltip | S | Editor3D, viewport |
| 1.11 | The selection shows as an outline around what is selected, in the accent color, seen through what covers it at lower strength; the box around a selected mesh goes (it stays as a Show ▾ option, Bounds). Prefab instances keep the accent; a hovered entity gets a faint outline. Built for meshes; sprites and badges in the outline, hover from the GPU, the dashed Bounds box and the outline during Play are R.103 | M | Editor3D, viewport, renderer |
| 1.12 | Board first: the Outliner's Show Folders and Sort Z to A live only in Filter › View, which the Outliner board does not show; the board gives them one home (⋯ or Filter), then the code follows. The empty-space menu matches its board (Paste · Select All) | S | Outliner |

Exit test: 4.1 step 2, 4.7 steps 1–2, an `asset.open Meshes/Rover` without its extension, a click on each axis ball and a drag back to perspective, a selected rover outlined and not boxed, and the screenshots of every menu and the main frame next to the Main board with no item the cut lists remove.

### Phase 2: the document foundation

Nothing in later phases starts before rows 2.1 and 2.2.

| Row | What | Effort | Screens |
|---|---|---|---|
| 2.1 | `MEditorDocument` gains kind, asset id, editable/undo/dirty flags, the selection as entity ids with serial, source and ring, hidden and locked state, and view state per pane. `MTransactions::FRecord` stores selection before and after. Unit tests of the serial: none for the same selection, one when only the folder changes, a clear on Play, Stop and a tab switch | L | all |
| 2.2 | `FEditorDocumentContext` is passed to every panel. This mechanically replaces about 180 call sites of `GetShownWorld`, `GetSelection` and the like | L | all |
| 2.3 | Per-view flags in `FRenderFrame`: producers tag shapes by category, and each view filters by its own flags. Games keep `show` as the default set | L | Viewport, documents |
| 2.4 | Focus and key scopes: click-only focus, the routing order, the closed hover list, `CanRun` with a reason, key text from the registry. `HoldShortcuts` and ImGui keyboard navigation go | L | all |
| 2.5 | Commands: `--doc`, `--unsaved`, one input name per type | M | console |
| 2.6 | Documents become ImGui dock windows (`Title###doc-<id>`) in a document-only dock area with one tab row: dirty dot, overflow list, reorder, undock to a floating window and dock back. Edge drops and splits are refused. The Open asset editors in preference (Tab, Window). Each document draws one toolbar, its view and its side column. The Viewport dock tab, prefab strip, Asset Viewer and `asset.view` go. Ctrl W, Ctrl Tab and the tab menu | L | Main, PanelsLayouts |
| 2.7 | The generic asset document, with the mesh as its 3D variant. Data assets are editable, with undo | M | AssetDocument |
| 2.8 | Saving: Ctrl S and Ctrl Shift S, and one Save prompt | M | dialogs |
| 2.9 | Autosave, the lock file, recovery, and session restore | L | dialogs |
| 2.10 | The document cost rule and `show documents` | M | documents |

Exit test: 4.2, 4.7 steps 1–2, 4.13 and 4.16, plus eight documents open within the section 6 budget, with the preference on Window once.

### Phase 3: several scenes

| Row | What | Effort | Screens |
|---|---|---|---|
| 3.1 | Each scene document owns its edit world. `GetSceneDocument` and every other "the one scene" path go. Any number of scenes open; only the last open scene has no ×; the session restores them all | L | Main, Editor3D |
| 3.2 | Play runs the active scene in its own play world, and `play.start --doc`. The other scenes stay paused and read-only until Stop | M | Main, Editor3D |
| 3.3 | The memory of each open world in `show documents` | S | documents |

Exit test: 4.18, plus eight documents, three of them scenes, open within the section 6 budget.

### Phase 4: find and select

| Row | What | Effort | Screens |
|---|---|---|---|
| 4.1 | References index (background, incremental); Used By everywhere; References popover; Replace References…; Select Users of | L | Assets, documents |
| 4.2 | Outliner: eye and label, declared type icons, natural sort, keys, inline folder rename, tokens that keep the tree, virtualization, property columns | L | Outliner |
| 4.3 | Viewport picking: outermost first, click again to drill, double-click for the exact part; box select by centre; hover outline | M | Viewport |
| 4.4 | The shared entity menu with Select Same ▸; visibility, isolate and lock per document; the text clipboard | M | ContextMenus |
| 4.5 | Content Browser: two columns, folder tiles, virtualized tiles, Back/Forward, keys, inline rename, drag to folders, the menu, the preview tab | L | Assets |
| 4.6 | Palette: one box with prefixes, Ctrl P, ranking, commands acting on the highlighted row, console lines. ` is unbound in the editor | M | Commands |
| 4.7 | Menus item by item per `UILanguage.md` 3 (File, Edit, Entity, Window, Help; Build & Run ▾); Alt 1–4 and F11; Layout ▸; the main toolbar per `UILanguage.md` 1.2; the three-part status bar | M | Main |
| 4.8 | Mesh and prefab thumbnails (needs R.54) | M | Assets |
| 4.9 | Asset operations: one model for rename, move, duplicate, delete, new folder and import. Names checked first; a journal; all or nothing; rollback at the next start after a crash; path fix-ups; the project trash; the delete dialog with Restore. A test hook kills the editor mid-operation | L | Assets |
| 4.10 | The asset history: Ctrl Z and Ctrl Y while the Content Browser has focus, Edit menu titles that name the target, an undo checked like any operation | M | Assets |

Exit test: 4.3 step 1, 4.4, 4.5 steps 1–2, 4.7 step 3, 4.12 and 4.19, at `EditorScale` size, within the section 6 budgets.

### Phase 5: edit fast

| Row | What | Effort | Screens |
|---|---|---|---|
| 5.1 | Details header; the single ↺ mark; label right-click fixed | M | Inspector |
| 5.2 | Numbers: click to type, Tab order, relative operations, decimals as needed, units shown; `property.set` with axis paths and `--op` | M | Inspector |
| 5.3 | Multi-edit: "—" per axis, edits only what was touched, name chips; multi-asset documents for editable kinds | M | Inspector |
| 5.4 | Asset field picker, Use Selected, missing state | M | Inspector |
| 5.5 | Components ⋯, Add popover, flattened structs, conditions, named list elements | M | Inspector |
| 5.6 | Details with nothing selected shows the document (World Settings merged in); New Pinned Copy for every panel | M | Inspector |
| 5.7 | The view control and Show ▾ in the document toolbar, acting on the active pane; corner labels only with several panes; per-pane mode and Show (built on 2.3); Show cut to 10; bookmarks in the view control | M | Editor3D |
| 5.8 | Snap chips with values, [ and ], pivot; drag feedback, cancel, faded axes | M | Editor3D |
| 5.9 | Prefabs: editing in place (Ctrl E and double-click with the same entity, breadcrumb, dimmed and unpickable scene, the prefab's tree and Details, its own undo, Esc to leave with the Save prompt, nested levels), Overrides list, Make Prefab with several roots and by dragging to a folder, Group, propagation as a rebase | L | PrefabEditor3D, Inspector |
| 5.10 | Repeat Last; Undo History popup with Copy as Commands, over a document's history or the asset history | S | Commands |

Exit test: 4.3, 4.5, 4.6, 4.8, 4.9, 4.10, 4.11 and 4.17, at `EditorScale` size.

### Phase 6: settings, problems, keys

| Row | What | Effort | Screens |
|---|---|---|---|
| 6.1 | The one Settings window: scope chips, sections by job, descriptions, declared scope, state hidden | M | ProjectSettings |
| 6.2 | Keyboard Shortcuts page with inline clash handling | M | Commands |
| 6.3 | Problems from every source, Reveal, F4, Fix; the build modal goes | M | Main |
| 6.4 | One task model; toasts with an action | M | WidgetLibrary |
| 6.5 | The Input map document | M | InputActions |

Exit test: 4.14 and 4.15.

### Later, in this order

1. Floating windows as separate OS windows, for a second monitor. This needs a swapchain per window, per-monitor DPI and input routing. (XL) Until then a window floats inside the main window.
2. Import settings and Reimport. Mesh, texture and sound documents become editable, and multi-asset documents then cover them.
3. Prefab variants; prefab Simulate.
4. Selection sets (`set:Name`).
5. Inline editing in Outliner columns; a List view and Favorites in the Content Browser.
6. Maths and units in number fields; Alt-drag to duplicate; reopening closed tabs; pinned tabs.
7. Real Font, Widget, Style and Flipbook editors; the input live test; scene thumbnails.
8. Vertex snap, align and distribute; measuring; game view and Eject while playing; a key sheet.

## 9. Owner decisions (2026-12-08)

1. **Several scenes open at once: yes, now.** Each scene is a document with its own world. Play runs the active scene; the others stay paused and read-only until Stop. Only the last open scene has no ×. Built in Phase 3, right after the document foundation (2.1, 5.4).
2. **Esc clears the selection, last.** Esc first cancels a drag, closes a popup, clears a focused search or stops piloting; only when none of those applies does it clear the selection. Ctrl Alt Z brings it back (2.2, 2.4).
3. **Content Browser file operations are safe and undoable.** Ctrl Z undoes them while the Content Browser has focus, from an asset history separate from the documents'. They are listed in Undo History, keep references by id and fix up stored paths, are checked before they start, run all or nothing, survive a crash, and delete goes to a project trash with Restore (5.1, rows 4.9 and 4.10).
4. **Each document keeps its own side panels:** confirmed (2.1).
5. **Autosave** every 2 minutes and before Play, Build and Restart, with recovery after a crash; quitting with unsaved work still asks: confirmed (5.7).

The ` key was not asked again: it stays unbound in the editor (row 4.6).

**2026-12-09, on the first UX boards:**

6. **No split and no side-by-side documents, anywhere.** An asset editor opens docked as a tab or undocked as a window, by the Editor setting Open asset editors in: Tab | Window (default Tab). A tab can be dragged out to a window and docked back. Several scenes stay possible as tabs (2.1, row 2.6).
7. **Prefabs are edited in place.** Ctrl E or a double-click on an instance edits the prefab inside the same scene tab: breadcrumb, the rest dimmed and unpickable, the Outliner and Details on the prefab, Esc or the breadcrumb to return, Ctrl S saves the prefab. From the Content Browser a prefab opens in its own tab (5.5, row 5.9).
8. **One clear UI language, no bloat.** One row of chrome per document; nothing repeated per pane; short menus with each item in one place; panel headers with a search, one action and ⋯; the boards show exactly what the editor has. The rules are in `UILanguage.md`.

## 10. Decisions on the reviews

One line per review point. P = power user, S = simplicity, B = engineering.

| Point | Decision |
|---|---|
| P1 one visible document; floats overlap | Changed by owner decision 6: no split groups. Each document is self-contained, and any of them can be undocked into a window to sit next to another. OS windows stay in Later because they are XL (B13) |
| P2 copies of Details only | Done: one rule, New Pinned Copy for every panel (2.6). It replaces Lock and New Details |
| P3 30 meshes give 30 tabs | Done: the preview tab on Space (2.1). Pinned tabs stay in Later; the preview tab solves the tab spam |
| P4 a hand-built selection is lost to Esc | Done: Esc clears only as the last step of its chain (owner decision 2); a selection ring with Ctrl Alt Z/Y in Phase 2 brings any selection back. Selection sets go to Later |
| P5 no batch edit of assets | Done as a rule: multi-asset documents for editable kinds (2.1, row 5.3). For meshes they arrive with import settings |
| P6 swap across the project by hand | Done: Replace References… in row 4.1, with the index (4.3) |
| P7 hidden focus rules | Done: only a click moves focus; a closed hover list; Undo and Delete titles name the target (2.4) |
| P8 inconsistent command syntax | Done: positional first input, errors from the schema, Copy as Commands, Repeat Last (2.3) |
| P9 the backbone comes last | Done: the transaction fix is in Phase 1; scopes, autosave and recovery are in Phase 2, before any feature phase. Texture and Sound documents are the generic shell |
| P10 one scale target | Done: section 6 |
| P11 fixed Outliner columns | Done: any property path as a column, sortable. Inline edit goes to Later; Details already edits the selection |
| P12 slow drill | Done: double-click picks the exact part. No toggle: one more mode is not worth it |
| P13 cross-document paste | Done: a text clipboard; dragging rows to a folder runs Make Prefab (2.5) |
| P14 the drawer is too small | Done: a full-width bottom dock, Ctrl Space to show or hide it, F11 to maximize it. No overlay mode, because two hosting modes would be one rule too many |
| P15 scope; cuts | Done: Show Tips Again, the hover hints, the Debug preset and the same-name folder hint are cut. Phase exits are scripted workflows |
| S1 swapping right column | Done: self-contained documents. The simp-02 mismatch can no longer happen |
| S2 several routes per job | Done: the Jobs table (section 3); Ctrl O, `, palette tabs, the second Alt key for the Content Browser, New Details and the extra Shortcuts and Startup Scene entries are cut. The palette is search over the same commands, not a second route |
| S3 verbs plus tokens | Done: tokens are the one way; Select Same ▸ writes them; Select All/None/Invert stay |
| S4 three marks in Details | Done: ↺ only, in the prefab tone on instances. The per-field dot and Details' Modified filter are cut |
| S5 Phase 1 is wide | Done: Phase 1 is the owner's fixes only; the generic document comes before kind toolbars; Used By waits for the index |
| S6 scope to move to Later | Done for all items except the strip's overflow list, which docking gives for free. Prefab variants, Unpack Completely, Ctrl Shift T, Favorites, List view and the recorder are all in Later or cut. Several scenes and file-operation undo came back in by owner decisions 1 and 3 |
| S7 over-built palette | Done: one box with prefixes; command keys act on the highlighted row; no Alt Enter; no inline inputs yet |
| S8 two settings windows | Done: one Settings window with scope chips (2.7) |
| S9 the drawer starves the browser; History in a global drawer | Done: full-width bottom dock at 32%; History is a popup over the active document |
| S10 eight status-bar items | Done: three |
| S11 too many camera and play states | Done: bookmarks only in the view control; Play, Pause/Step, Stop; Simulate, G and Eject go to Later; Esc stops Play only while the game has the keyboard |
| S12 input names | Done: one input name per type, one resolver (2.3) |
| S13 focus-scoped Ctrl Z | Done: Ctrl Z acts on the active document. The one exception, by owner decision 3: while the Content Browser has focus, it undoes file operations from their own history |
| S14 phases not tied to workflows | Done: each phase names its workflows as its exit test |
| B1 the document foundation is XL | Done: Phase 2, rows 2.1 and 2.2, with nothing after it starting first |
| B2 two architectures; a custom strip | Done: ImGui dock windows in a document-only area. Unlike B's proposal, the side panels live inside each document (S1, P1). That removes the multi-instance panel problem, because they are widgets drawn by the document, not dock panels. Pinned copies use `Details.N` ids, re-created from the session |
| B3 global view flags | Done: row 2.3, and a fixed preview environment (rows 1.5, 2.7) |
| B4 meshes are not editable | Done: the kinds table marks them read-only. 4.2 now compares meshes instead of editing them |
| B5 focus-dependent undo | Done: Ctrl Z acts on the active document, with the Content Browser as the one named exception (S13) |
| B6 one history target; an event bus | Done: `--doc`; the selection as serial plus source, polled; selection in `FRecord` |
| B7 transactions across documents | Done: propagation is a rebase outside other documents' undo (5.5) |
| B8 display names need a resolver | Done: row 1.1 ships both, plus the hint fix |
| B9 hidden order | Done: the index comes before Used By; the row model is built with reveal; focus is in Phase 2; dirty state is per kind (row 2.1) |
| B10 prompts block scripts | Done: `--unsaved=`; `-Exec` fails clearly |
| B11 documents have no cost rule | Done: row 2.10, section 6 |
| B12 continuous edits are not commands | Done: the discrete/continuous rule, and closing with an open transaction cancels it (2.3) |
| B13 dishonest effort sizes | Done: sizes revised; OS windows are XL in Later |
| B14 quick wins; cuts | Done: Phase 1. Maths and units, Alt-drag, the Ctrl Tab popup and the folder hint are in Later or cut; relative `+ - * /` stays, because multi-edit needs it |

## References

These are inspiration only: ideas were taken, never assets.

- **Unreal Editor:** asset editors that carry their own panels and open docked or in their own window; editing a level instance in place; Browse to Asset, Ctrl E and Ctrl P; the reset arrow; view, mode and Show menus per viewport; snap chips with values; a Save checklist; restoring autosaves; four pinnable copies of Details and the browser.
- **Unity:** search tokens; the Overrides dropdown; clicking again to drill into a prefab; scene visibility and pick toggles.
- **Godot:** scene tabs with their own undo; Quick Open.
- **Blender:** hover Ctrl C/V on fields; relative input in number fields; Repeat Last; spreadsheet columns over data.
- **Houdini:** panes bound to one network; parameter spreadsheets.
- **VS Code / JetBrains:** the preview tab; one palette with prefixes; key scopes; a keymap that handles clashes; Problems with F4-style stepping.
- **Figma:** the properties panel shows the document when nothing is selected, and "Mixed" for differing values.
- **Photoshop / Substance:** documents, each with its own history, around global tools.
