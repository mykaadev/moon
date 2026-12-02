# UI

The UI module is the engine's UI layer: one style, three fonts, an icon set and a library of widgets, on top of Dear ImGui. The Launcher, the editor, the Insights viewer and the debug panels draw with it, so they all look and behave the same. [Guide 5](../Guides/05-BuildingToolUI.md) uses it step by step.

## The parts

| Part | Header | Does |
| --- | --- | --- |
| `SUI` | `UI/Widgets/SUI.h` | the widgets: text, buttons, fields, tables, properties, logs, tabs, panels, notifications, dialogs |
| `SUIFontScope`, `SUIDisabledScope`, `SUIIdScope` | `UI/Widgets/SUIScopes.h` (included by `UI/Widgets/SUI.h`) | scopes that change how the widgets inside them draw |
| `SUICanvas` | `UI/Widgets/SUICanvas.h` | a region for custom drawing: rectangles, lines, text, and the mouse |
| `MUIContext` | `UI/MUIContext.h` | the style, the fonts, the panels and the notifications of one application |
| `MUIPanelRegistry` | `UI/MUIPanelRegistry.h` | the panels the UI draws, docked or floating, and which are open |
| `FUIPanelDesc`, `FUIPanelState`, `FUIPanel` | `UI/Data/` | a panel's description, which panels are open, and a registered panel |
| `FUILayout`, `FUILayoutNode`, `FUILayoutFloating` | `UI/Data/FUILayout.h` | a layout as data: the dock tree, the floating panels and the open panels |
| `FUILayouts` | `UI/Library/FUILayouts.h` | reads and writes layouts as TOML, and finds nodes and docks in them |
| `FUIStyle`, `FUIColors`, `FUIMetrics` | `UI/Data/FUIStyle.h` | the look as data: color tokens, sizes, density, scale |
| `FUIStyles` | `UI/Library/FUIStyles.h` | makes a style for a density and scale, and picks a tone's colors from it |
| `EUIButton`, `EUIFont`, `EUITone`, `EUIDensity`, `EUIDock`, `EUIIcon`, `FUIColumn`, `FUIChipColors`, ... | `UI/UITypes.h` | the small types the widgets take, and the icons as characters of the icon font |

No public header includes ImGui; `MUIContext` only declares two ImGui types by name in its private part. The module depends on Core, and uses ImGui privately. The [Engine module](EngineModule.md) depends on it, so every application and game has it.

## The context

`MApplication` creates the `MUIContext` right after the ImGui context, with the style of the `ui.Density` and `ui.Scale` settings and the display scale, and destroys it before the ImGui context. `Application.GetUI()` returns it.

| Call | Does |
| --- | --- |
| `SetDensity(Density)`, `SetScale(Scale)` | change the look and keep it as the user's choice, in `ui.Density` and `ui.Scale` |
| `SetStyle(Style)` | changes the look for this run only, such as in a test, for example `FUIStyles::Make(EUIDensity::Comfortable, 1.25f)`; the next density or scale change replaces it |
| `SetDefaultLayout(Name)` | the layout the panels start with when the user has none, and that **Reset Layout** brings back; the editor sets `Level design` |
| `SetDisplayScale(Scale)` | changes the display scale, for example on another monitor |
| `GetStyle()`, `GetScale()` | the look, and pixels per design pixel |
| `GetPanels()` | the [panel registry](#panels-and-layouts) |
| `SetPanelsVisible(bVisible)`, `ArePanelsVisible()` | shows or hides all panels at once, as the developer key does |
| `FocusPanel(Id)` | opens a panel and brings it to the front |
| `IsPanelShown(Id)` | true while the panel is open and can be seen: the front tab of its stack, or a window of its own; `GetPanels().FindDesc(Id)` gives its description |
| `IsPanelInFront(Id)` | true when the panel is open and its tab is the one shown, or it floats |
| `MovePanel(Id, Dock)` | moves a panel to a dock, or `EUIDock::Floating`, in the next frame |
| `ApplyLayout(Name)`, `ResetLayout()` | switches to a preset or saved [layout](#layouts), or back to Default |
| `SaveLayoutAs(Name)`, `OpenSaveLayoutDialog()` | saves the current layout under a name, directly or after asking for one |
| `GetLayoutName()`, `IsLayoutModified()`, `GetLayoutNames()` | the layout in use, whether the user changed it, and every layout to choose from |
| `SetSettingsFile(Path)` | reads the layout from a file, and writes it there when it changes and on exit |
| `Notify(Kind, Text)` | a message in the bottom-right corner, for 4 seconds (errors 8) |
| `DrawOverlays()` | draws the panels and the notifications; the application calls it once per frame |

The context travels with the ImGui context, which the coding standard accepts as global by design: widgets find it there, so no widget call takes a context argument.

## The style

### Color tokens

From the approved design. Tests check the main tokens against it, and that the Normal, Muted, Faint and status text colors have 4.5:1 contrast on every surface that holds text. The Quiet and Dim tones are below that on purpose: they are for text that may fade, such as hints.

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
| `TextQuiet` / `TextDim` | `#6B7280` / `#4A505C` | notes beside other text (defaults, sources, times) / empty values, such as a dash |
| `Picture` | `#151A24` | behind thumbnails, template pictures and empty viewports |
| `PopupLine` / `DangerLine` | `#353B47` / `#5A2A30` | the border of menus, popups and notifications / of destructive buttons and error notifications |
| `Accent` / `OnAccent` | `#86A9F4` / `#0D1220` | focus, selection, primary action, "differs from default" / text on it |
| `Ok` / `Warning` / `Error` | `#7DCB9A` / `#E6B061` / `#EE7D86` | status |
| `Agent` / `Prefab` | `#C2B0F4` / `#8FD3E0` | AI agent changes / prefabs, commands, code |
| `AxisX` / `AxisY` / `AxisZ` | `#EE6B6B` / `#7DCB7A` / `#6E9BF5` | gizmos |

`EUITone` names a meaning (`Normal`, `Muted`, `Faint`, `Quiet`, `Dim`, `Accent`, `Ok`, `Warning`, `Error`, `Agent`, `Prefab`); widgets take a tone, and `FUIStyles::GetToneColor(Style, Tone)` gives its color.

**Chips and tags** take a designed pair for each tone instead of a tint of the tone's color: `FUIStyles::GetChipColors(Style, Tone)` gives the fill and the text, such as `#16301F` / `#8FDCAB` for `Ok`, `#3A2E14` / `#F2CC8F` for `Warning`, `#3A1A1E` / `#F5A3AA` for `Error`, `#1D2740` / `#A9C2F8` for `Accent` and `#2A2F39` / `#C5CAD3` for `Normal`.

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
| Small / small mono text | 11 / 10.5 | 11.5 / 11 |

All in design pixels, multiplied by the display scale and the user's scale (`FUIStyle::Scale`, from 0.5 to 3; the menus offer 1, 1.25 and 1.5). Text sizes are em sizes, as in design tools. The display scale is the screen's content scale without its pixel density: the UI works in window coordinates, and the renderer turns those into pixels on a high-density screen.

### Fonts

| `EUIFont` | Font | Used for |
| --- | --- | --- |
| `Text` | Inter Regular | values, names, body text |
| `Strong` | Inter SemiBold | panel titles and headers |
| `Title` | Inter SemiBold, large | dialog titles |
| `Section` | Inter SemiBold, small | SECTION LABELS |
| `Mono` | JetBrains Mono Regular | paths, ids, commands, logs |
| `Small` | Inter Regular, small | notes, tags, table headers, menu notes |
| `MonoSmall` | JetBrains Mono Regular, small | states and keys beside other text, ids in details |

The fonts are compiled into the program (C++26 `#embed`), so no application needs font files at run time. They are subsets: Latin text and punctuation, plus box-drawing characters for the monospace font. Both are under the SIL Open Font License; the license files are next to the fonts in `Engine/Source/Runtime/UI/Resources/Fonts`.

### Icons

`EUIIcon` lists the icons. They come from Lucide (ISC license), merged into the two Inter fonts, so an icon can sit inside any label: `SUI::Button("Build", EUIButton::Primary, EUIIcon::Build)`, or `SUI::IconText(EUIIcon::Search)` to build a string. The icon font holds only the icons in `EUIIcon`.

To add an icon: pick it on lucide.dev, add its name to the subset list of the font tool, make a new subset of the Lucide font, and add the value to `EUIIcon`. The tool is a temporary script (the repository keeps only the result); `Resources/Fonts/README.md` lists the sources, versions and the subset.

## Widgets

Call widgets every frame, from `OnUpdate`. A widget that changes a value returns true in that frame.

**Units.** Spacings and fixed widget sizes are design pixels (`SUI::Space(8.0f)`, `FUIColumn::Width`, `InitialsTile` size); the UI scales them. Region sizes (`BeginPanel`, `BeginLog`, `Card` width, `SetNextWidth`) are screen pixels; compute them from `GetAvailableSize()` and `Scaled()`.

**Identity.** A label is also the identity of a widget in its panel. Two widgets with the same label need `"Label##Unique"`.

### Text

| Call | Draws |
| --- | --- |
| `Text(Text, Tone)`, `TextWrapped`, `TextMono`, `TextInFont` | a line of text in a tone or font |
| `Title`, `Heading`, `SectionLabel` | dialog titles, panel headings, CAPITAL LABELS |
| `Icon(Icon, Tone)` | an icon, as wide as its glyph and as tall as the line, with the glyph's visible shape (read from the font atlas, without the empty rows around it) centered on whole pixels; `IconButton` centers its icon in its square the same way |
| `Message(Tone, Text)` | an icon that matches the tone, and wrapped text |
| `Badge(Text, Tone)` | a rounded status chip, such as "Built · Development", in the tone's chip colors |
| `Tag(Text, Tone)`, `TagOnLastItem(Text, Tone)` | a small squared tag, such as "Cheat" or "plugin"; or one inside the right end of the last widget, such as "step 6" on a button |
| `Swatch(Color)`, `Dot(Color)` | a small square or dot on the text line, such as a timer's color key |
| `Image(TextureId, Size)` | a texture, such as the picture of a viewport; the id comes from the renderer's texture (`MTexture::GetUITextureId`) |
| `TextClipped(Text, Width, Tone)` | text cut with "…" at `Width`, the whole text as a tooltip |
| `InitialsTile(Initials, Color, Size)` | a square placeholder picture |
| `Card(Id, Title, Description, bSelected, Width)` | a selectable card; true when clicked |

### Buttons and fields

| Call | Notes |
| --- | --- |
| `ToolButton(Label, Icon, Tone, MinWidth)` | a quiet toolbar button whose icon and label take the tone's color, such as the editor's Play |
| `Button(Label, Kind, Icon)`, `WideButton(Label, Kind, Icon, Reserve)`, `IconButton(Icon, Tooltip, Kind)` | kinds: `Primary` (one per view), `Secondary`, `Ghost`, `Danger`, `Outline` (a thin border, for toolbars), `Alert` (an outlined action about a problem, such as "Next Hitch"); `WideButton` fills the width less `Reserve` pixels |
| `NavItem(Icon, Label, bSelected)` | a sidebar entry |
| `Checkbox(Label, bValue)`, `Switch(Label, bValue)` | |
| `ToggleChip(Id, Label, Color, bOn)` | a rounded chip in a color, bordered while off and filled while on, as a filter |
| `Segmented(Id, Options, Selected, Tooltips, Width)`, `GetSegmentedWidth(Options)` | options side by side; with a width, they share it equally |
| `TextField(Id, Value, Hint, Font, Tone)`, `SearchBox(Id, Text, Hint)` | an `FString`; up to 1023 bytes. The tone colors the text, and `Error` also the border |
| `CommandField(Id, Value, Hint, bFocus, OnKey)` | a monospace line for typed commands, without a frame; returns `Submitted` (Enter) or `Cancelled` (Escape); `OnKey` gets Tab, Up and Down and can replace the text |
| `DragFloat(Id, Value, {.Min, .Max, .Speed, .Unit, .Decimals})` | drag, or double-click to type |
| `CurveField(Id, Curve, Width)` | an [`FCurve`](CoreUtilities.md#fcurve) as a small graph; a click opens the curve editor: double-click adds a key, a drag moves one, a right-click sets its mode (constant, linear, cubic), smooths or deletes it; the chosen key's time and value can be typed; Line, Ease and Flat replace the curve with a common shape over its range |
| `SetNextWidth(Width)` | the width of the next field; negative leaves that much room on the right |
| `GetButtonWidth(Label, Icon)`, `GetFieldHeight(Font)` | the width a button will take and the height of a field, for laying out rows |

Fields fill the width of their panel unless `SetNextWidth` says otherwise; in a `BeginWindow` window they are 160 design pixels wide.

### Layout

| Call | Does |
| --- | --- |
| `SameLine(Spacing)`, `Space(Height)`, `Separator()`, `Indent(Width)` / `Unindent(Width)` | place widgets |
| `AlignRight(Width)`, `AlignCenter(Width)` | moves the next widget, `Width` pixels wide, to the right edge or the middle of the space left on the line. In a window that sizes itself to its content, such as a dialog, the right edge is that of the content drawn before the line, so a width measured short never widens the window |
| `AlignMiddle(Height)` | moves the next widget, `Height` pixels tall, to the vertical middle of where it sits, on a whole pixel: the bar in a menu bar, the row in a table, a field's height elsewhere. Text that follows on the line sits as a field's label does |
| `BeginMiddle(Id)`, `EndMiddle(Id)` | widgets stacked one under another, such as a name over a path, kept in the vertical middle of a table row or a line; the stack's height is measured each frame |
| `GetPanelMargin()` | the space between a panel's edges and its content, scaled; an edge-to-edge panel indents its other content by it |
| `BeginFramedGroup()` / `EndFramedGroup(Fill, Border)` | widgets in a frame drawn behind them, such as the editor's play controls |
| `AlignToFields()` | lines the text of this line up with the fields and buttons beside it |
| `BeginGroup()` / `EndGroup()` | a block that `SameLine` treats as one widget |
| `BeginWindow(Title, bOpen)` / `EndWindow()` | a floating panel; call `EndWindow` in every case |
| `BeginFullWindow(Id, Surface)` / `EndFullWindow()` | the whole window as UI |
| `BeginOverlay(Id, Position, Size, Kind, bInteractive)` / `EndOverlay()` | a window without a title bar at a fixed place; a width or height of 0 makes it fit its content, on both axes. `EUIOverlay`: `Strip` (see-through chrome with an accent edge below, the console), `Corner` (a small see-through box, the stats), `Popup` (a raised box with a rounded border, suggestions) |
| `BeginPanel(Id, Size, Surface, bBorder)` / `EndPanel()` | a region; size 0 fills the rest |
| `PanelHeader(Title, Detail)` | the title strip of a panel |
| `GetAvailableSize()`, `Scaled(Size)`, `MeasureText(Text)`, `MeasureText(Text, Font)`, `MeasureTextHeight(Text, Width)`, `GetLineHeight(Font)`, `GetItemSpacing()` | measurements, in screen pixels |
| `GetPixelDensity()` | drawable pixels per UI pixel: 2 on a screen at 200 %. A picture drawn for the UI, such as a viewport's, is this much larger to stay sharp |
| `GetWorkPosition()`, `GetWorkSize()` | the main window's area below the menu bar |
| `GetCentralPosition()`, `GetCentralSize()` | the area between the docked panels, where the game draws |

### Tables, properties, logs, tabs

| Call | Does |
| --- | --- |
| `BeginTable(Id, Columns, Height, bShowHeader)`, `TableRow`, `TableColumn`, `EndTable` | a striped table with a fixed header in small faint text, and no column lines. A row is tall enough for a field with the cell padding above and below, so it never grows; `TableColumn` starts each cell at the row's middle, so fields, icons and text, in any font size, line up across the row |
| `TableRow(Height)` | a row of a given height before scaling, such as one density's for a list that has its own; never less than a field needs |
| `IndentGuides(Depth, Step)` | a faint line down the row for each level of a tree, `Step` pixels apart from the cell's left, as the Outliner and the Content Browser's folders draw |
| `Splitter(Id, Size, Min, Max, Height, bShrinksRight)` | a bar between two areas side by side that a drag moves, changing `Size` within `Min` and `Max`; true in the frame the drag ends, to keep the size |
| `SelectableRow(Id, bSelected, Height)`, `WasDoubleClicked()` | a selectable row; widgets drawn after it sit on top. In a table, the selected or hovered color is the row's background, over the whole row and its gutter |
| `BeginProperties(Id)`, `Property(Label, bChanged)`, `EndProperties` | a label/value grid with striped rows; a changed property gets the changed mark |
| `MarkRowChanged()` | the one mark for a row that changed or is not saved: a blue dot over the row's left edge, the same few pixels in from the edge of the panel the row is in (a docked window, or a sub-panel with its own padding or border), so every mark lines up. A table that starts in the panel's margin has its rows' stripe, selection and hover colors carried out to the panel's edge, and the mark lies on them; a table beside other content keeps its colors and its mark at its own edge. It takes no room; call it after the row's `SelectableRow` |
| `BeginLog(Id, Size, Kind)`, `LogLine(Text, Tone)`, `LogEntry(Time, Category, Message, Tone)`, `EndLog(bFollow)` | monospace lines that follow the newest line. `EUILog`: `Boxed` (a sunken box with stripes), `Rows` (20 px striped rows on the panel, the Output Log), `Plain` (lines on the surface below, the console). `LogEntry` writes a quiet time, an 88 px category column and the message |
| `BeginTabs`, `BeginTab`, `EndTab`, `EndTabs` | tabs |

### Menus

| Call | Does |
| --- | --- |
| `BeginMainMenuBar()` / `EndMainMenuBar()`, `MenuBarBrand(Name)` | the 30 px menu bar at the top of the window, and the program's name in bold at its start |
| `BeginBottomBar(Id, Height, Surface)` / `EndBottomBar()` | a bar along the bottom of the window, such as a status bar; the panels' space ends above it, and bars begun earlier sit lower |
| `BeginMenu(Label, bEnabled)` / `EndMenu()` | a menu |
| `OpenPopupMenu(Id)`, `BeginPopupMenu(Id)` / `EndPopupMenu()` | a menu that opens from a button, such as ⋯ |
| `MenuItem(Label, Shortcut, bChecked, bEnabled)` | an item: an accent check column on the left, the label, and the shortcut as a quiet note on the right; true when chosen |
| `PanelMenuItems()` | a check item for each registered panel, under a capital label for each group: a closed panel opens, an open panel behind another tab comes to the front, the panel in front closes |
| `LayoutMenuItems()` | the LAYOUTS section of a Window menu: presets and saved layouts with a dot on the current one and "engine" or "yours", **Save Layout as…**, and **Reset to** the program's default layout ("Default" in a game, "Level design" in the editor) |
| `LayoutStatus()`, `GetLayoutStatusWidth()` | "Layout: Name · modified" at the end of a menu bar, and the width it takes |

### Feedback

| Call | Does |
| --- | --- |
| `Tooltip(Text)` | text when the mouse rests on the last widget |
| `BeginTooltipPanel()`, `EndTooltipPanel()` | a tooltip of any widgets, such as a picture: true while the mouse rests on the last widget, then draw and end it |
| `BeginDragSource(Type, Payload)`, `EndDragSource()`, `GetDragged(Type)` | drag and drop: the last widget starts a drag carrying Payload as a Type (true while it goes on: draw what follows the mouse, then end it); what a drag of a Type carries now, so targets can show they take it |
| `ProgressBar(Fraction, Overlay)` | a progress bar |
| `CommandLine(Command)` | "Same as running" and the command, with a copy button |
| `Notify(Kind, Text)` | a notification in the corner |
| `OpenConfirm(Id)`, `ConfirmDialog(Id, Title, Text, ConfirmLabel, Kind)` | a modal question; returns `Confirmed` or `Cancelled` when answered |
| `BeginDialog(Id)` / `EndDialog()`, `DialogButtons(ConfirmLabel, Kind, bCanConfirm)` | a dialog of your own, opened with `OpenConfirm`: a title, the content, then the last row with "Enter = default · Esc = cancel", then the confirm button and Cancel on the right. Enter takes the confirm button, or Cancel when the confirm button destroys something |
| `CloseDialog()` | closes the dialog being drawn, such as a palette after it ran a command |

### Keyboard and focus

| Call | Does |
| --- | --- |
| `IsShortcutPressed(Shortcut, bWhileTyping)` | true in the frame the keys are pressed with exactly those modifiers. `Shortcut` names the keys with spaces between, modifiers first: `"Ctrl Shift N"`, `"Del"`, `"F2"`, `"Alt P"`, `"Esc"`, `"Up"`. False while a text field has the keyboard, unless `bWhileTyping` |
| `IsCtrlDown()`, `IsShiftDown()` | true while Ctrl or Shift is held, such as for a click that adds to a selection or selects a range |
| `WantsKeyboard()` | true while the UI keeps the keyboard; false while keys go to the program, such as a game in a panel that passes keys |
| `IsAnyItemActive()` | true while a widget is held or typed into, such as a number being dragged: an edit lasts until it is false |
| `FocusNext()` | gives the keyboard to the next widget, such as a dialog's search field |
| `KeepLastVisible()` | scrolls just enough to show the last widget, such as a row chosen with the arrows |

### Canvas

`SUICanvas Canvas(Id, Size)` takes `Size` pixels at the cursor, clips drawing to it, and reacts to the mouse as one widget. Coordinates are pixels from its top-left corner.

| Call | Does |
| --- | --- |
| `FillRect(Min, Max, Color, Rounding)`, `StrokeRect(...)`, `Line(From, To, Color, Thickness)`, `DashedLine(From, To, Color, Dash, Gap)`, `FillCircle`, `StrokeCircle` | shapes |
| `Text(Position, Text, Color)`, `TextInBox(Min, Max, Text, Color)`, `TextWrapped(Position, Width, Text, Color)` | text, optionally cut at a box or wrapped |
| `IsHovered()`, `WasClicked()`, `WasDoubleClicked()`, `WasPressed()`, `GetMousePosition()`, `GetSize()` | the mouse (`WasPressed`: any button went down over it this frame) and the size |
| `IsDragging(Button)`, `GetMouseDelta()`, `GetWheel()` | a button held after pressing on the canvas (left, right or middle), the mouse's move this frame, the wheel over the canvas |
| `Image(TextureId, Min, Max)`, `ImagePart(TextureId, Min, Max, UvMin, UvMax, Tint)` | a texture inside the canvas, or part of one, tinted |
| `GetDrop(Type)`, `BeginDragSource(Type, Payload)` | the canvas as a drop target: an `FUIDrop` with `bOver` while a drag of the Type is over it, `bDropped` in the frame it is let go, and its `Payload`; the canvas as a drag source, called before any widget inside it |
| `Icon(Icon, Center, Height, Color)` | an icon at any size, centered on a point |

### Scopes

| Type | While it exists |
| --- | --- |
| `SUIDisabledScope(bDisabled)` | widgets are off when `bDisabled` is true |
| `SUIFontScope(Font)` | text uses `Font` |
| `SUIIdScope(Id)` | widgets with the same label in different rows stay apart, such as a Delete button in each row |

## Panels and layouts

A panel is a window that the UI draws for you, docked or floating. Register it once, for example in `OnStart`, and unregister it when you are done:

```cpp
Application.GetUI().GetPanels().Register({
    .Id = "MyGame.Stats",          // unique and stable: layouts refer to it
    .Title = "Game Stats",         // the tab title
    .Group = "My Game",            // the group in the Window menu
    .Icon = EUIIcon::Terminal,
    .DefaultDock = EUIDock::Right,
    .bOpenByDefault = true,
    .Draw = [this]()
    {
        DrawStats();
    },
});
```

A panel that is renamed lists its earlier ids in `OldIds`, so layouts and open states saved under them still find it.

| `MUIPanelRegistry` call | Does |
| --- | --- |
| `Register(Desc)` | adds a panel; its id must be new |
| `Unregister(Id)` | removes it, and remembers whether it was open |
| `SetOpen(Id, bOpen)`, `IsOpen(Id)`, `HasOpenPanels()` | open state |
| `GetPanels()` | the panels, in registration order |
| `SaveState()`, `LoadState(State)` | which panels are open, for saving |

- **Docking.** The UI keeps a dock space over the window, with the center left free for the game. A [layout](#layouts) says where panels go; a panel that the layout does not name goes to its `DefaultDock`: `Left`, `Right`, `RightTop`, `RightBottom`, `Bottom`, `Center`, or `Floating`.
- **Open state.** A panel opens by default when `bOpenByDefault` is set. After that, the user's choice wins, and a panel that registers later still gets its saved state.
- **Closing.** A tab is only its title, with no close button: the tab menu and the Window menu close panels, except one with `.bCanClose = false`, such as the viewport of an editor. Every tab stack marks its tab in front with an accent line.
- **A count on the tab.** A panel with `.GetCount` shows the number it returns after its title, such as new or waiting items; 0 shows none.
- **Edge to edge.** A panel with `.bEdgeToEdge = true` has no padding at its sides, so a list's rows reach its edges, as the Outliner's do; it indents its other content, such as a search bar, by `SUI::GetPanelMargin()`.
- **Keys.** A panel with `.bPassesKeys = true` leaves the keyboard to the program while it has focus, as the editor's viewport does for the game it plays; other panels take arrow keys for moving between widgets.
- **Tab menu.** Right-click a panel's tab or title bar: the panel's name, then **Close**, **Close Other Tabs**, **Move to Left**, **Move to Right**, **Move to Bottom**, **Float**, **Reset to Default Place**. Items for where the panel already is are off, and **Close Other Tabs** is off when the stack holds no other tab.
- **Draw callbacks** must not register or unregister panels.

### Layouts

A layout is where every panel goes: a tree of splits and tab stacks, the floating panels, and which panels are open. The user's layout is saved as TOML, and read back at the next start:

```toml
[Layout]
Name = "Debug"
Format = 1
Modified = true                  # the user changed it after choosing it

[[Node]]
Id = 1                           # the first node is the root
Split = "X"                      # "X": children side by side; "Y": one above the other
Ratio = 0.72                     # the first child's share of the space
Children = [2, 3]

[[Node]]
Id = 2
Tabs = ["Scene.Viewport"]
Central = true                   # the central area, where the game shows through
Docks = ["Center"]

[[Node]]
Id = 3
Tabs = ["Debug.Stats", "MoonMiner.Run"]
Active = "MoonMiner.Run"         # the tab in front
Docks = ["RightBottom", "Right"] # panels whose DefaultDock is one of these land here too

[[Floating]]
Panel = "Debug.Insights"
Rect = [80, 60, 900, 460]        # x, y, width, height, in design pixels from the window's top-left

[Panels]
Open = ["Debug.Insights", "Debug.Stats", "MoonMiner.Run"]
Closed = []
```

- **The user's layout.** `MApplication` keeps it at `~/.local/share/Engine/Layouts/<UserFileName>.toml` (Linux; the application's `UserFileName`, or its title when that is empty), writes it a second after each change and on exit, and reads it at start. Automated runs (`-ExitAfterFrames`) neither read nor write it, so screenshots show the layout they ask for. Files in the older format, with only `[Panels]`, still load.
- **Presets.** `Default`, `Level design`, `Debug`, `Minimal` and `Insights` (the profiler over the whole window) live in `Engine/Config/Layouts/` and are compiled into every program. A preset opens the panels it names; other panels open as their description wants, and its `[Panels]` section opens and closes them by id. The panels a user opened and closed last time win over a preset's lists; on a first run, and in automated runs, the preset decides. The parts of a preset that hold no registered panel are left out, and the rest takes the space, so the editor presets also suit a game.
- **Saved layouts.** **Save Layout as…** writes the current layout to `~/.local/share/Engine/Layouts/<UserFileName>/<Name>.toml`; the Window menu lists it after the presets, marked "yours". The preset names are taken.
- **Modified.** Moving, docking, floating, opening or closing a panel marks the layout as modified; resizing does not. Choosing or saving a layout clears the mark.
- **Unknown panels.** Ids that no registered panel has, such as the panels of a plugin that is off, stay in the file. When such a panel registers later in the session, a docked one goes back to its tab stack; a floating one returns to its place the next time the layout is applied.
- **Readable sizes.** When a layout is built, a column beside the central area is at least 280 design pixels wide and a row at least 160 high, up to half the space. A floating panel is kept inside the window.
- `-Layout=Debug` on the command line shows the overlay with that layout, and `-ShowPanels=Id,Id` with those panels open and in front, for scripts and screenshots.

## What comes next

Planned: the editor's command menus, property grid, asset and entity pickers and viewport, which live in the editor today, become UI widgets any tool can use; background tasks with progress.
