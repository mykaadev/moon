# UI review: the built UI against the canvas

At the end of step 2, every screen that is built was compared with its approved board on the [design canvas](README.md): the Launcher, the developer overlay (panels, layouts, menus, Output Log, Insights), the console with its stats corner and Console Variables panel, and the Input panel. Each difference got one of three decisions:

- **Code**: the code drifted from the board without a reason, so the code changes.
- **Canvas**: the code has a real reason to differ, so the board changes to match it. This is kept to what is strictly needed.
- **Later**: the board shows something that belongs to a later step; it goes to the [backlog](../Backlog.md) or stays with its step.

Reviewed on 2026-12-01 against canvas version `1796079838-ff0f`. The "Canvas" rows were applied in version `1796086314-4b13`; where the new boards chose details of their own (cyan suggestion types, the Save Layout dialog's keys line and toast, the Templates page with folders and "Use this template"), the code follows them.

## Everywhere

| Difference | Decision | Why |
| --- | --- | --- |
| The display's pixel density counted twice in the UI scale, so the UI was about 25 % too large on high-density screens | Code | The renderer already turns window coordinates into pixels |
| Chips and tags drew the tone's color over a 16 % tint of itself | Code | The StyleGuide gives each tone a designed pair, such as `#16301F` / `#8FDCAB` for success; `SUI::Badge` (pills) and the new `SUI::Tag` (squared) use them |
| Tab bars showed ImGui's tab-list arrow, close buttons and a collapse arrow | Code | A tab is only its title; the tab menu and the Window menu close panels |
| The active tab's accent line showed only in the focused stack | Code | Every stack marks its active tab |
| Tabs: one font and color for all, a 20 px strip, the menu on right-click only | Canvas | ImGui's docking draws every tab alike and has no room for a ⋯ button in a tab; ContextMenus already says right-click |
| The menu bar was 20 px with the moon icon only | Code | 30 px with the "Moon" wordmark |
| Window menu: separator rules for groups, icons, checks on the right, an extra separator | Code | Plain capital section labels, an accent check column on the left, ● for the current layout |
| Layout status in muted 12 px | Code | Name in the normal text color |
| Tab menu: no title row; "Close other tabs" always on | Code | A title row, and the item is off when the stack has no other tab |
| Notifications: one window for all, icons, tinted text | Code | One card per notification with a dot |
| The Save Layout dialog: buttons on the left, no hint | Code | Buttons on the right, Cancel as a ghost button, "Enter saves · Esc cancels" |
| "Save layout as…" asks for a name; the toast says where it went | Canvas | A name must be chosen, since preset names are refused; the board's text named the wrong folder |
| ContextMenus' tab menu has "Close Ctrl W" and "Move to ▸" | Canvas | PanelsLayouts is the approved tab menu; shortcuts come with commands |
| PanelsLayouts' data: "Waiting for your OK", no Stats or Input panels, an old layout file format | Canvas | Built and documented after the approval |

## Developer overlay

| Difference | Decision | Why |
| --- | --- | --- |
| The game drew under the whole window, so the menu bar hid the HUD | Code | The game draws in the central area |
| The View menu (density, UI scale) and the "F1 hides this" hint are on no board | Canvas | Games have no preferences window |
| Output Log: one string per line, 16 px rows in a bordered box | Code | Time, a category column and the message on 20 px striped rows |
| Output Log toolbar (All · Warnings · Errors, filter, Clear) is on no board | Canvas | Needed to read a busy log |
| Insights frame graph: no header or legend, 72 px, solid budget lines labelled on the left | Code | Header with the frame count and legend, 104 px, dashed lines labelled "16.7 ms · 60 fps" on the right |
| Insights timeline: no ruler, a short "Main" column, labels cut | Code | A ruler, "Main thread" with a subtitle, labels only where they fit |
| Insights timers: left-aligned numbers without units, no swatch | Code | Right-aligned ms / µs, a color swatch, long maximums in red |
| Insights Record button: "Pause" with icons, filled when paused | Code | Outlined "Stop recording" in red / "Record" |
| Insights "Next hitch": ghost button on the left, stops at the last hitch | Code | Outlined in red at the right end, wraps to the first |
| Insights zone colors by name, not by category | Canvas | The capture records names only |
| Insights sessions, channels, zoom, the details panel, Counters and Log tabs | Later | The standalone Insights viewer in the backlog |

## Console, stats and Console Variables

| Difference | Decision | Why |
| --- | --- | --- |
| The console strip was opaque with a border all round, 40 % high | Code | See-through chrome, a 2 px accent edge below, 52 % high |
| Output in a bordered box with striped rows | Code | Plain lines on the strip |
| Line colors: echo in accent, output in code gray, read-only refusals in red | Code | Echo in the text color, output muted, refusals of read-only settings in amber |
| Suggestions: 740 px wide, 8 rows, square border | Code | 520 px under the typed text, 6 rows, rounded border, values in amber |
| Suggestion types in purple on the board | Canvas | Purple is for AI-agent work only |
| Wording of the placeholder, the first line and `help` | Code | As on the board |
| Stats corner at the top right | Canvas | Bottom right is where notifications appear, and Main puts the play stats top right |
| Stats corner opaque with a border and white text | Code | See-through, green text |
| "Steps 1" without the maximum; "0 fps" while measuring | Code | "Steps 1 / 4" and "measuring…" |
| `stat unit` also shows UI time and "Insights paused" | Canvas | UI is its own traced zone; the numbers stop while the trace is paused |
| Console Variables: checkboxes and segmented controls instead of text fields | Canvas | The same typed settings as Project Settings |
| A changed value is not marked | Code | Amber when it differs from the default |
| Filter bar: kinds first, then "Filter" | Code | The filter first, "Filter, e.g. r. or game.", then All · Cheat · Read at start |
| Set by and Flags drawn as badges | Code | Set by as tags; flags as plain colored text |
| Footer: two lines, a primary button | Code | One line and a secondary button, "Save changes to User"; with no user file the button is off and says why |
| "ReadOnly" on the board | Canvas | "Read at start": files and the command line can still set it |
| The bottom layer named "Engine" | Canvas | "Default": it holds what the code registers, game settings included |
| The command line layer in purple | Canvas | Cyan, the color of commands and code |
| A reset button on rows the console changed | Canvas | Project Settings has the same button, and one system serves both |
| A "live in the running game" header | Canvas | Docked panels take their title from the tab |

## Input panel

| Difference | Decision | Why |
| --- | --- | --- |
| Actions as a table with cut names | Code | Lamp cards: a dot, the full name and idle / triggered / context off |
| Sticks as 18 px squares in a table cell | Code | A 120 px round pad for each two-axis action |
| Events oldest first, as "frame Action pressed by Key" | Code | Newest first, "W → Move", green when triggered, amber when blocked |
| A Contexts table and the gamepad line instead of one "pause menu" checkbox | Canvas | A game defines its own contexts; the board's checkbox is an editor test |

## Launcher

| Difference | Decision | Why |
| --- | --- | --- |
| The projects header on two rows | Code | One row: Projects, the count, a 240 px search, Open Other…, New Project |
| The list with a header row and column lines | Code | Rows only: a thumbnail with initials, the name and path, the status and when it was opened |
| No toolchain card | Code | A TOOLCHAIN card at the bottom of the sidebar |
| No thumbnail in the details | Code | A 100 px picture area |
| Output: a small line when idle | Code | A 210 px panel, "Output · Idle", with a progress track; the state line and bar take the build's color |
| Details actions | Code | "Open in Editor" with a "step 6" tag, and a ⋯ menu with Show in Folder and Remove |
| A missing folder offers nothing | Code | "Locate Folder…" |
| The configuration control with a label, not full width | Code | Full width, no label |
| The command's text color | Code | `#C5CAD3` |
| The brand | Code | 22 px moon, "Moon" bold, "Engine 0.1 · Development", 220 px sidebar |
| Straight quotes and three dots | Code | Curly quotes and … |
| Template list | Code | Cards in a grid with a picture |
| New Project form: bordered panels, labels beside the fields, no name check | Code | ‹ back, labels above, a name check with an icon and a red border, duplicates refused, "MyGame" to start |
| "Will create" as a plain list | Code | A tree drawn with ├─ and └─ |
| "Created" as a toast | Code | A green line in Output |
| "Never built" on the board | Canvas | "Not built": nothing records whether a project was ever built |
| Details fields: Modules | Canvas | Id, Version, Startup data, Folder: projects have no module list |
| The command as plain code | Canvas | A read-only field with a copy button |
| The create command with a short path | Canvas | The real path, so it runs as typed |
| No Templates page on the board | Canvas | The code has one |
| Narrow windows wrap | Canvas | The details go below the list |
| Open in Editor working | Later, now built | The [editor shell](../Decisions/EditorShell.md) opens from it |
| The 2D Side View and 3D Third Person template cards | Later | Templates come with their steps |
