# Tool Panels

A tool panel is a window for developers. Use one to see values while the game runs, or to change them. The same panel works in the editor and in the game, and players never see it. For the screens of the player, refer to [Game UI](GameUI.md).

![Sandbox with its developer panels open: its own panel on the right, and the Output Log at the bottom](Images/Reference-ToolUI.png)

## Make a panel

### 1. Register it

Give the panel an id and a function that draws it. The id is an `FName` constant of your module, so other code and layout files can name the panel. Do this when your game starts:

```cpp
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"

static constexpr FName DebugPanelId("MyGame.Debug");

#if !ENGINE_BUILD_SHIPPING
    FUIPanelDesc Panel(DebugPanelId, "My Game");
    Panel.Group = "My Game";
    Panel.bOpenByDefault = true;
    Panel.Draw = [this]() { DrawDebugPanel(); };
    Application.GetUI().GetPanels().Register(MoveTemp(Panel));
#endif
```

The `#if` removes the panel from the game that you give to players.

### 2. Draw it

The engine calls your function in each frame while the panel is visible. The function writes the whole panel each time, from top to bottom:

```cpp
void MMyGame::DrawDebugPanel()
{
    LUILibrary::Text(FString::Format("Enemies: {}", EnemyCount));
    LUILibrary::Checkbox("Infinite health", bInfiniteHealth);
    if (LUILibrary::Button("Add an enemy"))
    {
        AddEnemy();
    }
}
```

There are no objects to create or callbacks to bind. `LUILibrary::Button` draws the button and returns true in the frame when you click it. `LUILibrary::Checkbox` changes your variable directly.

### 3. Remove it

Do this when the game ends:

```cpp
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister(DebugPanelId);
#endif
```

### 4. Open it

- In the editor, click **Play**. The panel is in **Window > Debug** while the game plays.
- In the game, press **F1** to show the developer panels. Use the **Window** menu to open one.

You can drag a panel by its tab to a different place. The engine saves the layout.

A preset layout is an `.ini` file, with TOML inside, in a module's or a program's `Config/Layouts/` folder. The build embeds in each program the presets of that program and of the modules it links. No code registers them, and a game gets no editor preset. The file's `[Layout]` table must give its `Name` and its `Order`, a number that sorts the presets. Both are unique, and a missing or broken one stops the program. A program starts with the preset that its `FApplicationDesc::DefaultLayout` names, or with the one of `-Layout=Name` on its command line. **Window > Layout** lists **Default** and the layouts that the user saved. The file names panels by their ids. The ids of the engine's developer panels are in `FApplicationPanels`. The editor command `layout.check` fails when a preset names an id that no registered panel has.

## Common tasks

### Show a list of values

```cpp
if (LUILibrary::BeginProperties("Ship"))
{
    LUILibrary::Property("Speed");
    LUILibrary::Text(FString::Format("{:.0f} cm/s", Speed));

    LUILibrary::Property("Shield");
    LUILibrary::ProgressBar(Shield / MaxShield);

    LUILibrary::EndProperties();
}
```

### Change a number

Use a number field inside a list of values. You drag the field to change the number, or double-click it to type.

```cpp
LUILibrary::Property("Speed");
FUIDragFloat Options;
Options.Min = 0.0f;
Options.Max = 2000.0f;
Options.Unit = "cm/s";
LUILibrary::DragFloat("Speed", Speed, Options);
```

### Show a table

```cpp
static constexpr FUIColumn Columns[] = {FUIColumn::Stretched("Name"), FUIColumn::Fixed("Health", 60.0f)};
if (LUILibrary::BeginTable("Enemies", Columns))
{
    for (const FEnemy& Enemy : Enemies)
    {
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Text(Enemy.Name);
        LUILibrary::TableColumn();
        LUILibrary::Text(FString::Format("{}", Enemy.Health));
    }
    LUILibrary::EndTable();
}
```

### Show a problem in color

```cpp
LUILibrary::Text("Out of fuel", EUITone::Error);
```

The tones are `Normal`, `Muted`, `Faint`, `Quiet`, `Dim`, `Accent`, `Ok`, `Warning`, `Error`, `Special` and `Code`.

### Use two buttons with the same label

The label is also the identity of a widget, so two equal labels conflict. Add `##` and a different word. The engine does not show the part after `##`.

```cpp
if (LUILibrary::Button("Reset##Position"))
{
    Position = FVector2();
}
if (LUILibrary::Button("Reset##Speed"))
{
    Speed = 0.0f;
}
```

### Draw a graph or a map

Reserve an area with `WUICanvasWidget`, and draw in it:

```cpp
#include "UI/Widgets/WUICanvasWidget.h"

WUICanvasWidget Canvas("Map", FVector2(LUILibrary::GetAvailableSize().X, LUILibrary::Scaled(120.0f)));
Canvas.FillRect(FVector2(0.0f, 0.0f), Canvas.GetSize(), LUILibrary::GetStyle().Colors.RowAlt);
Canvas.FillCircle(PlayerPoint, 4.0f, LUILibrary::GetStyle().Colors.Accent);
if (Canvas.WasClicked())
{
    MoveTo(Canvas.GetMousePosition());
}
```

Positions start at the top left of the area. `LUILibrary::Scaled` makes a size follow the UI scale of the user.

### Show a row of tools

`LUILibrary::Tools` draws a row of icon buttons. It returns the one that was pressed, or `IndexNone`:

```cpp
#include "UI/Types/FUITool.h"

const TArray<FUITool> Shown = {
    FUITool("Rain", "Makes it rain where you drag", "Garden.Rain", bRain),
    FUITool("Undo", "Takes back the last stroke", EUIIcon::Undo),
};
const int32 Pressed = LUILibrary::Tools("Garden.Tools", Shown);
```

The name and the description show with the mouse on the button. The row breaks when the panel is narrow.

### Open a menu from a button

`LUILibrary::BeginMenuButton` draws a button with an arrow, and opens a menu under it:

```cpp
if (LUILibrary::BeginMenuButton("Garden.Season", Season, "Garden.Rose", "Season\nWhat grows now."))
{
    if (LUILibrary::MenuItem("Spring", "", Season == "Spring"))
    {
        Season = "Spring";
    }
    LUILibrary::EndPopupMenu();
}
```

The menu can hold any widget. Give `true` after the tooltip to make the button blue, such as while the choice is not the usual one. Leave the label empty for a button with only the icon.

To switch several things on and off, use `MenuSwitch`. It shows a box, and the menu stays open. `MenuChoice` does the same for one choice among several, with a circle. What people use less often can go in a fold, which opens in the same menu:

```cpp
if (LUILibrary::MenuSwitch("Roses", bRoses))
{
    bRoses = !bRoses;
}
if (LUILibrary::BeginMenuFold("Animals", bBees ? "1 on" : ""))
{
    if (LUILibrary::MenuSwitch("Bees", bBees))
    {
        bBees = !bBees;
    }
    LUILibrary::EndMenuFold();
}
```

The text at the right of a fold tells what is in it while it is closed. The menu remembers which folds were open.

### Icons

The icons are PNG files in the folder `Resources/Icons` of a module. The engine has these:

![The icons of the engine with their names](Images/Reference-Icons.png)

Use one by its name, such as `EUIIcon::Play`.

To add an icon of your own:

1. Make a white picture of 64 by 64 pixels with a clear background. Leave 5 pixels or more free on each side.
2. Save it as a PNG file in `Resources/Icons` of your module, such as `Source/Garden/Resources/Icons/Rose.png`.
3. [Build](BuildSystem.md) the project.
4. Write the name of the module, a point and the name of the file where the code wants an icon:

```cpp
if (LUILibrary::IconButton("Garden.Rose", "Plant a rose"))
{
    PlantRose();
}
```

This works everywhere that an `FUIIcon` goes: in buttons and tools, and in the `Icon` of a panel, an editor mode or an asset type.

A white, gray or black picture is drawn in the color of the text around it. A picture with colors keeps them. Other sizes work too: the engine makes each picture as large as its place.

To change an icon, also one of the engine, replace its file. The editor shows the new picture when you go back to its window. A Shipping program has the pictures inside it, so build it again.

An empty frame in place of an icon means that the name is wrong or that the file cannot be read. The **Output Log** says which.

### Ask a question in a dialog

Open it once with `OpenConfirm`, and draw it in each frame:

```cpp
if (LUILibrary::BeginDialog("Garden.Rename", "Rename the Garden"))
{
    LUILibrary::SetNextWidth(LUILibrary::GetDialogWidth());
    (void)LUILibrary::TextField("Name", Name, "Name");
    const EUIConfirm Answer = LUILibrary::DialogButtons("Rename");
    if (Answer != EUIConfirm::Waiting)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();
}
```

The title bar has minimize, maximize and close. `DialogButtons` reads the close button as **Cancel**. A dialog with its own buttons asks `LUILibrary::WasDialogClosed()`. `GetDialogWidth` is wider while the dialog is maximized.

### Find the code that drew a widget

The UI inspector records each widget that is drawn: its type, its box, its state, the style tokens that it reads, and the file and line that drew it. It records only while its panel is open.

1. In the command bar, type `ui.inspect` to open the **UI Inspector** panel.
2. Type `ui.inspect --at=120,48` to pick the widget at that point. The command names it and the windows and containers that hold it.
3. Add `--file=Widget.txt` to write each of them with its box, state, style tokens and line of code.
4. Type `ui.inspect` again to close it.

The panel shows a tree of the windows, opened down to the picked widget. Click a row to pick its widget. Below the tree are the box, the padding, the state and the line of code of the pick.

To pick with the mouse, click **Pick** or press Ctrl Shift C (the `ui.pick` command). The widget under the mouse shows in the tree and is marked on the screen: its box, its padding as a band, and a label with its type and id. A click picks it, and Esc ends the pick and does nothing else. While the pick lasts, a game gets no keys. Only the window in front counts.

Hold the mouse over a tree row to mark its widget. A widget without a label, such as an icon button, takes its tooltip as its id. Ids leave out their `##` part. The main menu bar holds its menus, and an open menu or popup is a window of its own.

A game screen records too: the screen, then each widget by its name, with its anchor, style, text, value and flags as the file writes them. Its **Asset** line is its table in the widget's `.asset` file, and **Drawn by** is the line of code that drew it. A screen drawn behind the panels is behind every window. UI that draws without widgets records itself with `MUIWidgetRecorder::AddWidget`, through `LUILibrary::FindRecording`.

The **Style** section lists the tokens that the shown widget reads, such as `Accent` or `FramePadding`, with their values. Type a new value to see it at once: a color as `#RRGGBB` or `#RRGGBBAA`, a padding as `8, 6`, a size as `3`. A value that is not valid shows in red and changes nothing. A dot marks each changed token. Its reset button, or **Reset All**, puts the values back. Changes last until the program closes and are not saved. To keep a color, set it under Colors in Settings.

From the console: `ui.style --token=Accent --value=#FF66AA` changes a token, `ui.style --token=Accent` resets it, and `ui.style` resets all. Tokens are the properties of `FUIColors` and `FUIMetrics`, found by name.

To open the line of code, click **Open Code**, click the line in the facts, or press Ctrl Shift O (the `ui.code` command). For a game widget, this is its line in the widget's `.asset` file. It opens in the code editor of **Settings > Editor > Code Editor** (`ui.CodeEditor`): Automatic takes the first of Rider, Visual Studio and VS Code that is installed. For another program, select **Command** and give **Code Editor Command** (`ui.CodeEditorCommand`), where `{File}` and `{Line}` stand for the line. Put quotes around a program with spaces in its path, such as `"C:\Program Files\MyEditor\editor.exe" --line {Line} {File}`. Without that program, the file opens in the program that Windows uses for it.

A panel that reads a key that is also a command's shortcut calls `LUILibrary::HoldShortcut` with the keys each frame. A panel that takes the whole keyboard, such as a flying viewport, calls `LUILibrary::HoldShortcuts`. The command then does not run, so Esc ends a pick and does not stop play. `LUILibrary::FindPressedCommand` finds the command whose shortcut was pressed. The editor runs it, and in a game the developer overlay runs it, so Ctrl Shift C and Ctrl Shift O also work in games.

The panel, the commands and the setting are not in Shipping builds.

### Add a panel to the editor itself

A panel that belongs to the editor, and not to a game, is part of an editor tool.

1. Make a class that derives from `MEditorTool`, with a `ToolId` and a constructor that takes `IEditorContext&`.
2. In its constructor, call `RegisterPanel` with the description of the panel.
3. In the `Register` of your editor module, add the tool to `MEditorToolRegistry` with an `FEditorToolDesc`.

See [Editor](Editor.md) for the whole example.

## Reference

### Panel description

| Value | Default | Meaning |
| --- | --- | --- |
| `Id` | necessary | An `FName` that no other panel has. The saved layout uses it, so do not change it. Lookups ignore letter case |
| `Title` | necessary | The text on the tab |
| `Group` | `General` | The section of the **Window** menu over a game, such as `FUIPanelGroups::Debug`, or a name of your own. The editor's **Window** menu uses `bMainSection` instead |
| `bMainSection` | off | The editor lists the panel at the top of its **Window** menu. All other listed panels are in **Window > Debug** |
| `MenuOrder` | `100` | The place in the editor's **Window** menu. Lower numbers come first. Equal numbers keep the order of registration |
| `bListed` | on | The editor's **Window** menu shows the panel. Turn it off for a panel that other places open |
| `ToggleCommand` | none | The command that opens and closes the panel. The editor's **Window** menu shows this command and its keys |
| `Icon` | none | The icon on the tab |
| `DefaultDock` | `Right` | Where the panel docks when it is open by default, or after **Reset to Default Place**: `Left`, `Right`, `RightTop`, `RightBottom`, `Bottom`, `Center` or `Floating`. Other panels float the first time that they open |
| `bDocksWhenOpened` | off | The panel docks at `DefaultDock` the first time that it opens, and does not float |
| `DefaultSize` | `320, 240` | The size of the panel the first time that it floats |
| `bOpenByDefault` | off | The panel is open the first time |
| `bCanClose` | on | The user can close the panel |
| `bEdgeToEdge` | off | Removes the space around the content |
| `bShowsScene` | off | The panel shows the open scene, as the Viewport does. With it in front of the documents' area, the panels about the scene stay |
| `bSceneOnly` | off | The panel is about the open scene, as the Outliner is. It steps aside while another document is in front |
| `GetCount` | none | A function that returns a number to show on the tab |
| `GetTooltip` | none | A function that returns the tooltip of the tab in the editor's row of documents, such as what the number counts. Without it, this is the title |
| `Create` | none | A function that runs once, before the first `Draw` |
| `Draw` | necessary | The function that draws the panel |
| `TabMenu` | none | A function that adds items to the menu of the tab |
| `Site` | the line that made it | The file and line that the UI inspector shows for the panel |

### Widgets

All of these are functions of `LUILibrary`.

| To make | Use |
| --- | --- |
| Text | `Text`, `TextMono`, `TextWrapped`, `Heading`, `SectionLabel`, `Badge`, `Link` |
| A button | `Button`, `IconButton` |
| A row of tools with icons | `Tools` |
| A choice | `Checkbox`, `Switch`, `Segmented` |
| A number | `DragFloat`, `DragInt`, `SliderFloat` |
| A name or a value that people type | `ValueField` |
| A text that is used as it is typed | `TextField`, `SearchBox` |
| A text of several lines | `TextArea` |
| A color or a curve | `ColorField`, `CurveField` |
| A layout | `SameLine`, `Space`, `Separator`, `BeginRegion`, `BeginTabs` |
| A list | `BeginProperties`, `BeginTable`, `BeginLog` |
| A table with thousands of rows | `WUILongListWidget::FindTableRows` in a `BeginTable` |
| A bar with parts, such as done and left to do | `WUICanvasWidget::PartBar` |
| A menu | `BeginMenu`, `MenuItem` |
| A long menu with a search | `WUIMenuSearchWidget` |
| A message | `Tooltip`, `Notify` |
| A dialog | `OpenConfirm`, `BeginDialog`, `DialogButtons`, `ConfirmDialog` |

Use `ValueField` for all text that you keep. It returns `EUIFieldEvent::Submitted` once, when the person leaves the field. `Esc` gives back the old text. `FUIValueField::Check` tells why a text cannot be used, and the field shows that reason:

```cpp
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"

FUIValueField Options;
Options.Check = LWorldCommandsLibrary::CheckName;
if (LUILibrary::ValueField("Name", Name, Options) == EUIFieldEvent::Submitted)
{
    Rename(Name);
}
```

Each `Begin` function has an `End` function. Call `End` only if `Begin` returned true. `BeginRegion` and `BeginLog` are different: they return nothing, so always call `EndRegion` and `EndLog`.

The last parameter of most widgets is `Site`, the line of code that draws the widget, for the UI inspector. Leave it out: it fills itself in. In Shipping it stays empty, so no source paths go into a game.

### Settings

| Setting | Default | Meaning |
| --- | --- | --- |
| `ui.Scale` | `1` | The size of all panels, from `0.5` to `3` |

### Colors

Each person picks their own colors in **Settings › Appearance**, under **Colors**. Click Blue, Iris, Azure or Silver for the accent. Below them, every color is listed by group, with a swatch, its hex value and a reset arrow. Text colors show their contrast on a panel, in red under 4.5:1. A change shows at once. **Reset Colors** puts all of them back.

The colors are saved in `Colors.ini`, in the folder of your user settings, as the lines of `FUIColors` that differ from the defaults. The editor, the Launcher and Insights all read this one file when they start. Runs without a user settings file, such as tests, do not read or write it. In code, `MUIContext::SetUserColors` changes them and `GetUserColors` reads them.

## How it works

`LUILibrary` draws with the Dear ImGui library, but the rest of the engine does not use that library directly. This keeps all panels in one style. Use only `LUILibrary` and `WUICanvasWidget` in your panels.

The middle of the main window is the documents' area. A panel docked there has no tab of its own: the row under the top bar shows it, and only the one in front draws. `MUIContext::GetDocumentPanels` lists them, in their order.

## Limits

- The drawing function runs in each frame. Do not do slow work in it.
- If two panels have the same id, the program stops with an error.

## Source

| Type | Responsibility |
| --- | --- |
| `LUILibrary` | The widgets |
| `WUICanvasWidget` | Draws shapes and reads the mouse |
| `MUIPanelRegistry` | Holds all panels |
| `MUIContext` | Owns the UI and its layouts |
| `MUIWidgetRecorder` | Records the widgets of each frame for the UI inspector |
| `WDeveloperToolsWidget` | Shows the panels on top of a game, with the menu bar and the command bar |
| `WCommandBarWidget`, `MCommandBarSource` | The one command bar; a source adds rows, such as the editor's assets and entities |
| `SStatsToolSubsystem`, `SOutputLogToolSubsystem` | Session subsystems that add the Stats and Output Log panels |
| `MEditorTool` | The base of a tool of the editor, which registers its panels |

The modules are in `Engine/Source/Engine/UI` and `Engine/Source/Engine/Application`.
