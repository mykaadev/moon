# UI

The UI module is the engine's UI layer: one style, three fonts, an icon set and a library of widgets, on top of Dear ImGui. The Launcher, debug panels, and later the editor and Insights draw with it, so they all look and behave the same. [Guide 5](../Guides/05-BuildingToolUI.md) uses it step by step; the [UI Framework design](../Design/UIFramework.md) explains the decisions.

## The parts

| Part | Header | Does |
| --- | --- | --- |
| `FUI` | `UI/UI.h` | the widgets: text, buttons, fields, tables, properties, logs, tabs, panels, notifications, dialogs |
| `MUIContext` | `UI/UIContext.h` | the style, the fonts, the panels and the notifications of one application |
| `FUIPanelRegistry`, `FUIPanelDesc`, `EUIDock` | `UI/UIPanels.h` | the panels the UI draws, docked or floating, and which are open |
| `FUIStyle`, `FUIColors`, `FUIMetrics` | `UI/UIStyle.h` | the look: color tokens, sizes, density, scale |
| `EUIIcon` | `UI/UIIcon.h` | the icons, as characters of the icon font |
| `EUIButton`, `EUIFont`, `EUISurface`, `FUIColumn`, ... | `UI/UITypes.h` | small types the widgets take |
| `FUICanvas` | `UI/UICanvas.h` | a region for custom drawing: rectangles, lines, text, and the mouse |

No ImGui type appears in these headers. The module depends on Core, and uses ImGui privately. The [Engine module](EngineModule.md) depends on it, so every application and game has it.

## The context

`MApplication` creates the `MUIContext` right after the ImGui context, with the default style and the display scale, and destroys it before the ImGui context. `Application.GetUI()` returns it.

| Call | Does |
| --- | --- |
| `SetStyle(Style)` | changes the look, for example `FUIStyle::Make(EUIDensity::Comfortable, 1.25f)` |
| `SetDisplayScale(Scale)` | changes the display scale, for example on another monitor |
| `GetStyle()`, `GetScale()` | the look, and pixels per design pixel |
| `GetPanels()` | the [panel registry](#panels-and-layouts) |
| `SetPanelsVisible(bVisible)`, `ArePanelsVisible()` | shows or hides all panels at once, as the developer key does |
| `ResetLayout()` | docks every panel where its description wants it, in the next frame |
| `SetSettingsFile(Path)` | reads which panels are open from a file, and writes it when that changes |
| `Notify(Kind, Text)` | a message in the bottom-right corner, for 4 seconds (errors 8) |
| `DrawOverlays()` | draws the panels and the notifications; the application calls it once per frame |

The context travels with the ImGui context, which the coding standard accepts as global by design: widgets find it there, so no widget call takes a context argument.

## The style

### Color tokens

From the approved design ([style guide artboard](../Design/UI/README.md)). Tests check that the code matches it, and that every text color has 4.5:1 contrast on every surface that holds text.

| Token | Value | Used for |
| --- | --- | --- |
| `Chrome` | `#0C0E11` | title bars, sidebars |
| `Base` | `#111317` | behind panels |
| `Panel` | `#181B21` | every panel, even rows |
| `RowAlt` | `#1C1F26` | odd rows of every list, table and log |
| `Raised` | `#1D2027` | popups, menus, notifications |
| `Section` | `#20242C` | category and table headers |
| `PanelHeader` | `#15181D` | the title strip of a panel |
| `Field` | `#0F1115` | text fields, code, logs |
| `Hover` | `#262A33` | rows and buttons under the mouse |
| `Line` / `LineSoft` | `#2B303A` / `#23272F` | panel edges / lines inside panels |
| `Control` / `ControlLine` / `ControlActive` | `#252932` / `#333944` / `#2A2F39` | secondary buttons / their border / the selected segment |
| `Text` / `TextMuted` / `TextFaint` / `TextCode` | `#E4E7EC` / `#A0A7B4` / `#858D9B` / `#C5CAD3` | values / labels / hints / log lines |
| `Accent` / `OnAccent` | `#86A9F4` / `#0D1220` | focus, selection, primary action, "differs from default" / text on it |
| `Ok` / `Warning` / `Error` | `#7DCB9A` / `#E6B061` / `#EE7D86` | status |
| `Agent` / `Prefab` | `#C2B0F4` / `#8FD3E0` | AI agent changes / prefabs, commands, code |
| `AxisX` / `AxisY` / `AxisZ` | `#EE6B6B` / `#7DCB7A` / `#6E9BF5` | gizmos |

`EUITone` names a meaning (`Normal`, `Muted`, `Faint`, `Accent`, `Ok`, `Warning`, `Error`, `Agent`, `Prefab`); widgets take a tone, and `Style.GetToneColor(Tone)` gives its color.

### Sizes

| Metric | Compact (default) | Comfortable |
| --- | --- | --- |
| Row height | 22 | 26 |
| Window padding | 8, 6 | 10, 8 |
| Frame padding | 6, 3 | 8, 5 |
| Item spacing | 6, 4 | 8, 6 |
| Rounding | 3 | 4 |
| Scroll bar | 10 | 12 |
| Body / mono / title / section text | 12 / 11 / 16 / 10 | 13 / 12 / 17 / 10.5 |

All in design pixels, multiplied by the display scale and the user's scale (`FUIStyle::Scale`: 1, 1.25 or 1.5). Text sizes are em sizes, as in design tools.

### Fonts

| `EUIFont` | Font | Used for |
| --- | --- | --- |
| `Text` | Inter Regular | values, names, body text |
| `Strong` | Inter SemiBold | panel titles and headers |
| `Title` | Inter SemiBold, large | dialog titles |
| `Section` | Inter SemiBold, small | SECTION LABELS |
| `Mono` | JetBrains Mono Regular | paths, ids, commands, logs |

The fonts are compiled into the program (C++26 `#embed`), so no application needs font files at run time. They are subsets: Latin text and punctuation, plus box-drawing characters for the monospace font. Both are under the SIL Open Font License; the license files are next to the fonts in `Engine/Source/Runtime/UI/Resources/Fonts`.

### Icons

`EUIIcon` lists the icons. They come from Lucide (ISC license), merged into the two Inter fonts, so an icon can sit inside any label: `FUI::Button("Build", EUIButton::Primary, EUIIcon::Build)`, or `FUI::IconText(EUIIcon::Search)` to build a string. The icon font holds only the icons in `EUIIcon`.

To add an icon: pick it on lucide.dev, add its name to the subset list of the font tool, make a new subset of the Lucide font, and add the value to `EUIIcon`. The tool is a temporary script (the repository keeps only the result); `Resources/Fonts/README.md` lists the sources, versions and the subset.

## Widgets

Call widgets every frame, from `OnUpdate`. A widget that changes a value returns true in that frame.

**Units.** Spacings and fixed widget sizes are design pixels (`FUI::Space(8.0f)`, `FUIColumn::Width`, `InitialsTile` size); the UI scales them. Region sizes (`BeginPanel`, `BeginLog`, `Card` width, `SetNextWidth`) are screen pixels; compute them from `GetAvailableSize()` and `Scaled()`.

**Identity.** A label is also the identity of a widget in its panel. Two widgets with the same label need `"Label##Unique"`.

### Text

| Call | Draws |
| --- | --- |
| `Text(Text, Tone)`, `TextWrapped`, `TextMono`, `TextInFont` | a line of text in a tone or font |
| `Title`, `Heading`, `SectionLabel` | dialog titles, panel headings, CAPITAL LABELS |
| `Icon(Icon, Tone)` | an icon |
| `Message(Tone, Text)` | an icon that matches the tone, and wrapped text |
| `Badge(Text, Tone)` | a rounded status label |
| `InitialsTile(Initials, Color, Size)` | a square placeholder picture |
| `Card(Id, Title, Description, bSelected, Width)` | a selectable card; true when clicked |

### Buttons and fields

| Call | Notes |
| --- | --- |
| `Button(Label, Kind, Icon)`, `WideButton`, `IconButton(Icon, Tooltip, Kind)` | kinds: `Primary` (one per view), `Secondary`, `Ghost`, `Danger` |
| `NavItem(Icon, Label, bSelected)` | a sidebar entry |
| `Checkbox(Label, bValue)`, `Switch(Label, bValue)` | |
| `Segmented(Id, Options, Selected, Tooltips)` | options side by side |
| `TextField(Id, Value, Hint, Font)`, `SearchBox(Id, Text, Hint)` | an `FString`; up to 1023 bytes |
| `DragFloat(Id, Value, {.Min, .Max, .Speed, .Unit, .Decimals})` | drag, or double-click to type |
| `SetNextWidth(Width)` | the width of the next field; negative leaves that much room on the right |
| `GetButtonWidth(Label, Icon)` | the width a button will take, for laying out rows |

Fields fill the width of their panel unless `SetNextWidth` says otherwise.

### Layout

| Call | Does |
| --- | --- |
| `SameLine(Spacing)`, `Space(Height)`, `Separator()` | place widgets |
| `BeginGroup()` / `EndGroup()` | a block that `SameLine` treats as one widget |
| `BeginWindow(Title, bOpen)` / `EndWindow()` | a floating panel; call `EndWindow` in every case |
| `BeginFullWindow(Id, Surface)` / `EndFullWindow()` | the whole window as UI |
| `BeginPanel(Id, Size, Surface, bBorder)` / `EndPanel()` | a region; size 0 fills the rest |
| `PanelHeader(Title, Detail)` | the title strip of a panel |
| `GetAvailableSize()`, `Scaled(Size)`, `MeasureText(Text)`, `GetItemSpacing()` | measurements, in screen pixels |

### Tables, properties, logs, tabs

| Call | Does |
| --- | --- |
| `BeginTable(Id, Columns, Height, bShowHeader)`, `TableRow`, `TableColumn`, `EndTable` | a striped table with a fixed header |
| `SelectableRow(Id, bSelected, Height)`, `WasDoubleClicked()` | a selectable row; widgets drawn after it sit on top |
| `BeginProperties(Id)`, `Property(Label)`, `EndProperties` | a label/value grid with striped rows |
| `BeginLog(Id, Size)`, `LogLine(Text, Tone)`, `EndLog(bFollow)` | striped monospace lines that follow the newest line |
| `BeginTabs`, `BeginTab`, `EndTab`, `EndTabs` | tabs |

### Menus

| Call | Does |
| --- | --- |
| `BeginMainMenuBar()` / `EndMainMenuBar()` | the menu bar at the top of the window |
| `BeginMenu(Label, bEnabled)` / `EndMenu()` | a menu |
| `MenuItem(Label, Shortcut, bChecked, bEnabled)` | an item; true when chosen |
| `PanelMenuItems()` | a check item for each registered panel, grouped; choosing one opens or closes it |

### Feedback

| Call | Does |
| --- | --- |
| `Tooltip(Text)` | text when the mouse rests on the last widget |
| `ProgressBar(Fraction, Overlay)` | a progress bar |
| `CommandLine(Command)` | "Same as running" and the command, with a copy button |
| `Notify(Kind, Text)` | a notification in the corner |
| `OpenConfirm(Id)`, `ConfirmDialog(Id, Title, Text, ConfirmLabel, Kind)` | a modal question; returns `Confirmed` or `Cancelled` when answered |

### Canvas

`FUICanvas Canvas(Id, Size)` takes `Size` pixels at the cursor, clips drawing to it, and reacts to the mouse as one widget. Coordinates are pixels from its top-left corner.

| Call | Does |
| --- | --- |
| `FillRect(Min, Max, Color, Rounding)`, `StrokeRect(...)`, `Line(From, To, Color, Thickness)` | shapes |
| `Text(Position, Text, Color)`, `TextInBox(Min, Max, Text, Color)` | text, optionally cut at a box |
| `IsHovered()`, `WasClicked()`, `GetMousePosition()`, `GetSize()` | the mouse and the size |

### Scopes

| Type | While it exists |
| --- | --- |
| `FUIDisabledScope(bDisabled)` | widgets are off when `bDisabled` is true |
| `FUIFontScope(Font)` | text uses `Font` |

## Panels and layouts

A panel is a window that the UI draws for you, docked or floating. Register it once, for example in `OnStart`, and unregister it when you are done:

```cpp
Application.GetUI().GetPanels().Register({
    .Id = "Debug.Output",          // unique and stable: saved state refers to it
    .Title = "Output",             // the tab title
    .Group = "Debug",              // the group in the Window menu
    .Icon = EUIIcon::Terminal,
    .DefaultDock = EUIDock::Bottom,
    .bOpenByDefault = true,
    .Draw = [this]()
    {
        DrawOutput();
    },
});
```

| `FUIPanelRegistry` call | Does |
| --- | --- |
| `Register(Desc)` | adds a panel; its id must be new |
| `Unregister(Id)` | removes it, and remembers whether it was open |
| `SetOpen(Id, bOpen)`, `IsOpen(Id)`, `HasOpenPanels()` | open state |
| `GetPanels()` | the panels, in registration order |
| `SaveState()`, `LoadState(State)` | which panels are open, for saving |

- **Docking.** The UI keeps a dock space over the window, with the center left free for the game. The first time, it docks each panel at its `DefaultDock`: `Left`, `Right`, `RightTop`, `RightBottom`, `Bottom`, `Center`, or `Floating`. Sides that no panel uses are not made. The user can drag panels to other places; `ResetLayout()` puts them back.
- **Open state.** A panel opens by default when `bOpenByDefault` is set. After that, the user's choice wins: the settings file keeps which panels are open, per user and per application, and a panel that registers later still gets its saved state. Panels the file does not know open by default.
- **Settings file.** `MApplication` keeps it at `~/.local/share/Engine/Layouts/<Title>.toml` (Linux). Automated runs (`-ExitAfterFrames`) neither read nor write it, so screenshots always show the default layout.
- **Draw callbacks** must not register or unregister panels.

Where panels sit after the user moves them is not saved yet: the layout file format with named layouts and presets is designed on the canvas and waits for approval.

## What comes next

The [UI Framework design](../Design/UIFramework.md#what-comes-next) lists the planned parts: dockable panels with saved layouts, a panel registry for plugins, menus and toolbars built from commands, a Details view from reflection, asset and entity pickers, background tasks with progress, and the viewport widget.
