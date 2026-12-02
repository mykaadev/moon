# 5. Building Tool UI

**Guide 5 of 18** · Previous: [4. Adding Content](04-AddingContent.md) · Next: [6. Writing Tests](06-WritingTests.md) · [All guides](../README.md#guides)

Debug panels, tool windows and the Launcher are built with the engine's UI layer: a set of widgets on top of Dear ImGui, with one look everywhere. This guide builds a debug panel, then shows the widgets a tool window needs. The [UI reference](../Reference/UI.md) lists every widget.

You need: a game class, as in [guide 3](03-WritingGameCode.md).

## Step 1: A debug panel

In Debug and Development builds, **F1** shows the developer overlay: a menu bar, and the panels docked around the game. The engine brings five panels: **Stats** and **Output Log**, open at first, and **Insights**, **Console Variables** and **Input**. Add your own in `OnStart`, and remove it in `OnShutdown`:

```cpp
#include "UI/Widgets/SUI.h"
#include "UI/MUIContext.h"

void OnStart(MApplication& Application) override
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Register({
        .Id = "MyGame.Player",
        .Title = "Player",
        .Group = "My Game",
        .Icon = EUIIcon::Entity,
        .DefaultDock = EUIDock::Right,
        .bOpenByDefault = true,
        .Draw = [this]()
        {
            DrawPlayerPanel();
        },
    });
#endif
}

void OnShutdown(MApplication& Application) override
{
#if !ENGINE_BUILD_SHIPPING
    Application.GetUI().GetPanels().Unregister("MyGame.Player");
#endif
}

#if !ENGINE_BUILD_SHIPPING
void DrawPlayerPanel()
{
    if (SUI::BeginProperties("Player"))
    {
        SUI::Property("Position");
        SUI::TextMono(FString::Format("{:.0f}, {:.0f}", Position.X, Position.Y));
        SUI::Property("Health");
        SUI::Text(FString::Format("{}", Health));
        SUI::EndProperties();
    }
}
#endif
```

![The Sandbox with its developer overlay](../Images/Sandbox.png)

- The UI draws the panel in a window that can be docked, moved and closed. **Window** in the menu bar lists every panel by group: choosing a closed panel opens it, and choosing an open one brings it to the front. Right-click a tab for **Move to Left**, **Float** and the rest.
- Where the panels are and which are open is remembered per user, between runs. **Window → Layouts** switches between the presets (Default, Level design, Debug, Minimal, Insights) and layouts you save with **Save Layout as…**; [Layouts](../Reference/UI.md#layouts) explains the file. A panel goes to its `DefaultDock` until the user moves it.
- `BeginProperties` and `Property` make a two-column grid with striped rows: the label on the left, the next widget on the right. Paths, ids and numbers that people copy go in `TextMono`.
- Everything stays inside `#if !ENGINE_BUILD_SHIPPING`, so it never ships.

Widgets are immediate mode: you draw them every frame, and there is nothing to create or destroy.

A tool that is not a game, or a window that should float outside the overlay, can draw a window directly: `if (SUI::BeginWindow("Tool")) { ... } SUI::EndWindow();`. Call `EndWindow` in every case.

## Step 2: Controls

```cpp
if (SUI::Button("Respawn", EUIButton::Secondary, EUIIcon::Refresh))
{
    Respawn();
}
SUI::Checkbox("Show colliders", bShowColliders);
SUI::Switch("Slow motion", bSlowMotion);

static constexpr FStringView Views[] = {"Lit", "Unlit", "Wireframe"};
SUI::Segmented("View", Views, SelectedView);

SUI::TextField("Filter", Filter, "Type a name");
SUI::DragFloat("Zoom", Zoom, {.Min = 0.1f, .Max = 4.0f, .Speed = 0.01f, .Unit = "x"});
```

- A widget that changes something returns true in that frame.
- Buttons come in four kinds: `Primary` (the main action, one per view), `Secondary`, `Ghost` (quiet, for toolbars and rows) and `Danger` (deletes, or cannot be undone).
- Icons come from `EUIIcon`. They are part of the font, so they sit inside any label.
- A debug panel changes debug state, such as a flag for drawing colliders. It does not change tuning values: those stay in data ([Coding Standard](../Reference/CodingStandard.md#code-and-data)).

Turn a group of widgets off with a scope:

```cpp
{
    SUIDisabledScope Disabled(IsBuilding());
    if (SUI::Button("Build", EUIButton::Primary, EUIIcon::Build)) { Build(); }
}
```

## Step 3: Lists and tables

```cpp
static constexpr FUIColumn Columns[] = {{"Name"}, {"Type", 120.0f}};
if (SUI::BeginTable("Entities", Columns, SUI::Scaled(240.0f)))
{
    for (int32 Index = 0; Index < Rows.Num(); ++Index)
    {
        SUI::TableRow();
        SUI::TableColumn();
        if (SUI::SelectableRow(Rows[Index].Name, Index == Selected))
        {
            Selected = Index;
        }
        SUI::Text(Rows[Index].Name);
        SUI::TableColumn();
        SUI::Text(Rows[Index].Type, EUITone::Muted);
    }
    SUI::EndTable();
}
```

Rows are striped, and the header stays in view while the list scrolls. A column with a width keeps it; the others share what is left. `SUI::WasDoubleClicked()` right after `SelectableRow` tells you that the row was double-clicked.

## Step 4: Tell the user what happened

```cpp
SUI::Notify(EUINotify::Success, "Saved the scene.");          // a message in the corner, for a few seconds
SUI::Message(EUITone::Error, "The name is already taken.");   // an icon and text, in place

if (SUI::Button("Delete", EUIButton::Danger)) { SUI::OpenConfirm("DeleteScene"); }
if (SUI::ConfirmDialog("DeleteScene", "Delete Arena?", "Two scenes reference it.", "Delete") == EUIConfirm::Confirmed)
{
    DeleteScene();
}
```

Draw `ConfirmDialog` every frame. It shows nothing until `OpenConfirm` opens it, and it returns `Confirmed` or `Cancelled` in the frame the user chooses.

## Step 5: Draw your own graphs

For a graph, a timeline or a gizmo, draw into a canvas. Coordinates are pixels from its top-left corner, and drawing is cut at its edges:

```cpp
#include "UI/Widgets/SUICanvas.h"

const SUICanvas Canvas("Speed", {SUI::GetAvailableSize().X, SUI::Scaled(60.0f)});
const FVector2 Size = Canvas.GetSize();
const FUIColors& Colors = SUI::GetStyle().Colors;
Canvas.FillRect({0.0f, 0.0f}, Size, Colors.Field);
for (int32 Index = 0; Index < Speeds.Num(); ++Index)
{
    const float X = Size.X * static_cast<float>(Index) / static_cast<float>(Speeds.Num());
    Canvas.FillRect({X, Size.Y * (1.0f - Speeds[Index])}, {X + 2.0f, Size.Y}, Colors.Accent);
}
if (Canvas.IsHovered())
{
    SUI::Tooltip("Speed over the last seconds");
}
```

The canvas reacts to the mouse like one widget: `IsHovered()`, `WasClicked()`, `GetMousePosition()`. The Insights panel draws its frame graph and timeline this way.

## Step 6: A whole-window tool

A program whose whole window is UI, like the Launcher, fills the window and divides it into panels:

```cpp
SUI::BeginFullWindow("MyTool");
const FVector2 Available = SUI::GetAvailableSize();

SUI::BeginPanel("Sidebar", {SUI::Scaled(200.0f), Available.Y}, EUISurface::Chrome, false);
if (SUI::NavItem(EUIIcon::Folder, "Projects", View == EView::Projects)) { View = EView::Projects; }
SUI::EndPanel();

SUI::SameLine(0.0f);
SUI::BeginPanel("Main", {0.0f, Available.Y}, EUISurface::Base, false);
SUI::Title("Projects");
SUI::BeginPanel("Output", {0.0f, SUI::Scaled(160.0f)});
SUI::PanelHeader("Output", "Building\xE2\x80\xA6");
SUI::BeginLog("Log", {0.0f, 0.0f}, EUILog::Plain);
for (const FString& Line : LogLines) { SUI::LogLine(Line); }
SUI::EndLog(true);
SUI::EndPanel();
SUI::EndPanel();

SUI::EndFullWindow();
```

The Launcher's code, in `Engine/Source/Programs/Launcher`, is a complete example.

## Rules that keep the UI consistent

- **Two kinds of size.** Spacings and the fixed sizes of widgets are design pixels: `SUI::Space(8.0f)`, a column width, an initials tile. The UI scales them for the display. Region sizes (panels, logs, field widths) are screen pixels: compute them from `SUI::GetAvailableSize()` and `SUI::Scaled()`.
- **Labels are identities.** Two widgets with the same label in one panel need `"Label##Unique"`; the text after `##` is not shown.
- **One primary button per view**, for the action most people want next.
- **Every action has a command-line twin.** When an action can also run from a terminal, show the command with `SUI::CommandLine`, as the Launcher does.
- **The accent means one thing**: focus, selection, the primary action, or "differs from the default". Do not use it for decoration.

## Next

[6. Writing Tests](06-WritingTests.md): protect your game's rules with unit tests.
