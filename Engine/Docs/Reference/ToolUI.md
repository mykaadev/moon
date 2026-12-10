# Tool UI

The engine has one UI layer for everything that is not the game's own screens: the editor, the Launcher, Insights and the debug panels a game adds. It is a set of widgets called through `SUI`, one style, and **panels** that dock, float and remember where they were. Because every tool uses it, every tool looks and behaves the same. A game's menus and HUD use [Game UI](GameUI.md) instead.

![Moon Miner with its developer panels: the game's own Moon Miner panel, the Output Log and Console Variables](../Images/Reference-ToolUI.png)

In a Debug or Development game, **F1** shows the panels over the game; in the editor they are docked around the viewport.

`Application.GetUI()` is the `MUIContext`: it owns the ImGui context and its window backend, so ImGui is reached only through the UI layer. Each frame the application calls `BeginFrame`, the program builds its UI, and `EndFrame` draws the panels and dialogs on top and hands the result to the renderer. `-Layout=Insights` and `-ShowPanels=Debug.Insights,MyGame.Player` pick the panels a run starts with.

## A panel

```cpp
// In OnStart
Application.GetUI().GetPanels().Register({
    .Id = "MoonMiner.Run",             // unique and stable: layouts refer to it
    .Title = "Moon Miner",
    .Group = "Moon Miner",             // its group in the Window menu
    .Icon = EUIIcon::Moon,
    .DefaultDock = EUIDock::Right,
    .bOpenByDefault = true,
    .Draw = [this]() { DrawDebugPanel(); },
});

// In OnShutdown
Application.GetUI().GetPanels().Unregister("MoonMiner.Run");
```

`Draw` runs every frame while the panel is open. Widgets are **immediate**: call them each frame, and one that changes a value returns true in that frame.

```cpp
void MMoonMinerGame::DrawDebugPanel()
{
    if (SUI::BeginProperties("Run"))
    {
        SUI::Property("Oxygen");
        SUI::Text(FString::Format("{:.1f}", Oxygen), Oxygen < 25.0f ? EUITone::Warning : EUITone::Normal);
        SUI::Property("God mode");
        SUI::Checkbox("##GodMode", bGodMode);
        SUI::EndProperties();
    }
    if (SUI::Button("Restart Run", EUIButton::Primary, EUIIcon::Play))
    {
        RestartRun();
    }
}
```

Wrap game panels in `#if !ENGINE_BUILD_SHIPPING`: Shipping builds have no developer panels.

## The widgets

| Group | Widgets |
| --- | --- |
| Text | `Text`, `TextMono`, `TextWrapped`, `Heading`, `SectionLabel`, `Tag`, `Badge`, `Message` |
| Buttons | `Button`, `IconButton`, `ToolButton`, `Checkbox`, `Switch`, `Segmented` |
| Fields | `TextField`, `SearchBox`, `DragFloat`, `DragInt`, `SliderFloat`, `ColorField`, `CurveField` |
| Lists | `BeginTable`/`TableRow`/`EndTable`, `SelectableRow`, `BeginProperties`/`Property`, `BeginLog`/`LogLine` |
| Layout | `SameLine`, `Space`, `Separator`, `BeginRegion`, `BeginTabs`/`BeginTab`, `Splitter` |
| Feedback | `Tooltip`, `Notify` (a message in the corner) |

`IconButton` can take a color for its icon, such as a quiet eye on a row. `BeginProperties` draws no line between a label and its value: the striped rows separate them. Keep `Separator` for menus; inside a panel, spacing does the job.

A label is also the widget's identity inside its panel; two widgets with the same label need `"Label##Unique"`.

**Canvas.** For a graph, a timeline or a gizmo, `SUICanvas` takes a region and draws rectangles, lines and text in it, and reports the mouse. It clips what comes after it in its scope, so give it a block of its own:

```cpp
{
    SUICanvas Canvas("FrameGraph", {SUI::GetAvailableSize().X, SUI::Scaled(80.0f)});
    Canvas.FillRect({0.0f, 40.0f}, {6.0f, 80.0f}, SUI::GetStyle().Colors.Ok);
}
```

A box is always given by its `Min` and `Max` corners. Given a place instead of an id, the same class covers an area of the window without taking room, under every panel or in the current one; games draw their screens with it:

```cpp
SUICanvas Hud(GamePosition, GameSize, EUICanvasLayer::BehindPanels);
Hud.Text(Font, 22.0f, {20.0f, 20.0f}, "SCORE 480", FColor::White());
```

While a mouse button holds the canvas, the UI keeps the keyboard. `SUI::IsKeyDown("W")` reads a held key by its shortcut name, as the viewport's flight does.

## The style

The look is data, `FUIStyle`: **color tokens** (`Panel`, `RowAlt`, `Text`, `TextMuted`, `Accent`, `Ok`, `Warning`, `Error`, the axis colors…) and **sizes** in design pixels (row height 22, text 12). Widgets take a tone, such as `EUITone::Warning`, rather than a color, so every panel stays in the same palette.

Color says what a thing is, never decorates. Folders are `Folder` amber (`FolderCurrent` for the one being shown), a kind of asset keeps its hue (`KindScene`, `KindMesh`…) on its icon, tile and type line, and an entity takes its kind's hue (`EntityLight`, `EntityCamera`, `EntityTerrain`, `EntityArea`, `Prefab`). Plain entities and sprites are grey (`EntityOther`); a disabled or hidden thing is `TextQuiet`:

```cpp
SUI::Icon(EUIIcon::Folder, SUI::GetStyle().Colors.Folder);
SUI::Icon(FEntityIcons::GetIcon(Entity), FEntityIcons::GetColor(Entity));  // the editor's entity rows
```

Text has three tiers: `Text` for names and values, `TextMuted` for labels, `TextFaint` for counts, units, times, hints and section labels. `TextQuiet` is for disabled things (a greyed menu row, a row hidden in the viewport) and `TextDim` only for the empty dash. `FUIStyles` picks colors from a style: `GetToneColor`, `GetChipColors`, `GetSurfaceColor`, `GetButtonColors`. The user's `ui.Density` (Compact or Comfortable) and `ui.Scale` resize everything, on top of the display's own scale.

## Docking and layouts

A **layout** says where every panel goes: a tree of splits and tab stacks, plus floating panels. A panel the layout does not name goes to its `DefaultDock`. The engine ships presets (Default, Level design, Insights); a program starts with one, which **Window → Layout** lists as **Default** beside the layouts you saved with **Save Layout As…**, and `-Layout=Insights` picks any. Right-click a tab to close it, close the other tabs of its stack, move it to a side or float it. The layout and which panels are open are kept between runs, in the user's settings folder.

Inside, a layout becomes ImGui dock nodes and the dock nodes become a layout again in one private library, `FUIDockTrees`, which works on dock-node ids; `MUIContext` keeps only the state: the dock node of each dock position and the tabs of panels that are not registered (`FUIDockTree`).

## Next

[Guide 10](../Guides/10-TestingAndProfiling.md) uses the Stats and Insights panels; [Editor](Editor.md) lists the editor's panels.
