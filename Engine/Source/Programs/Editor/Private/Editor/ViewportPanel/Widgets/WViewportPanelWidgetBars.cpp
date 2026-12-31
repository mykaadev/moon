#include "Editor/ViewportPanel/Widgets/WViewportPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportCommandsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIScopes.h"

/** The room between the groups of the bar, and between the buttons of one, in pixels at the normal size */
static constexpr float GroupGap = 8.0f;
static constexpr float ButtonGap = 2.0f;

/** The room for the name of a snap in the menu of snaps, and the width of its size, in pixels at the normal size */
static constexpr float SnapNameWidth = 48.0f;
static constexpr float SnapSizeWidth = 64.0f;

void WViewportPanelWidget::DrawSceneStrip()
{
    const FSceneStripView Strip = LViewportLibrary::GetSceneStrip(Data, Editor);
    if (Strip.Prefab.bShown)
    {
        DrawPrefabStrip(Strip.Prefab);
    }
    if (!Strip.Piloted.IsEmpty())
    {
        DrawPilotStrip(Strip);
    }
}

void WViewportPanelWidget::DrawPrefabStrip(const FPrefabStripView& Prefab)
{
    if (LUILibrary::Button("Show in Content Browser", EUIButton::Ghost))
    {
        (void)Editor.RunCommand("content.browse");
    }
    LUILibrary::Tooltip("Shows the prefab in the Content Browser");
    LUILibrary::SameLine(12.0f);
    if (LUILibrary::ToolButton("Collision", Prefab.bCollision ? EUIIcon::Check : EUIIcon::None,
            Prefab.bCollision ? EUITone::Accent : EUITone::Muted))
    {
        LViewportMenusLibrary::ToggleCollision(Editor.GetDebugDraw());
    }
    LUILibrary::Tooltip("Shows the colliders of still and moving bodies, and the triggers");
    LUILibrary::SameLine(2.0f);
    if (LUILibrary::ToolButton("Pivot", Prefab.bPivot ? EUIIcon::Check : EUIIcon::None, Prefab.bPivot ? EUITone::Accent : EUITone::Muted))
    {
        LViewportLibrary::TogglePivot(Data);
    }
    LUILibrary::Tooltip("Shows the prefab's origin, where an instance's place is");
    LUILibrary::SameLine(12.0f);
    if (LUILibrary::ToolButton(Prefab.bSimulating ? "Stop" : "Simulate", Prefab.bSimulating ? EUIIcon::Square : EUIIcon::Play,
            Prefab.bSimulating ? EUITone::Warning : EUITone::Ok))
    {
        Editor.RunCommand(Prefab.bSimulating ? "play.stop" : "prefab.simulate");
    }
    LUILibrary::Tooltip(Prefab.bSimulating
            ? "Throws the running copy away"
            : "Runs a copy of the prefab with its physics, flipbooks and behaviors; Stop offers to keep the values you change");
}

void WViewportPanelWidget::DrawPilotStrip(const FSceneStripView& Strip)
{
    LUILibrary::Icon(Strip.PilotedIcon, Strip.PilotedColor);
    LUILibrary::SameLine();
    LUILibrary::TextInFont(FString::Format("Looking through {}", Strip.Piloted), EUIFont::Small, EUITone::Accent);
    LUILibrary::SameLine();
    LUILibrary::TextInFont("moving or zooming the view moves the camera", EUIFont::Small, EUITone::Faint);
    LUILibrary::SameLine();
    if (LUILibrary::Button("Stop Looking Through Camera", EUIButton::Ghost, EUIIcon::X))
    {
        (void)Editor.RunCommand("view.stopPiloting");
    }
    LUILibrary::Tooltip("Stop Looking Through Camera\nGives the viewport back its own view; the camera stays where it is.");
}

void WViewportPanelWidget::DrawModes()
{
    const MEditorModeRegistry& Modes = Editor.GetApplication().GetRegistries().GetRegistry<MEditorModeRegistry>();
    if (Modes.GetAll().IsEmpty())
    {
        return;
    }

    // Lit in any mode but Select, so that nobody forgets that a click does something else
    const FEditorModeDesc* const Mode = Modes.FindDesc(Editor.GetMode());
    if (LUILibrary::BeginMenuButton("Viewport.EditorMode", Mode != nullptr ? FStringView(Mode->Name) : FStringView("Select"),
            Mode != nullptr ? Mode->Icon : FUIIcon(EUIIcon::MousePointer), "Mode\nWhat a click in the viewport does.", Mode != nullptr))
    {
        DrawMenu(LViewportMenusLibrary::BuildEditorModeMenu(Editor));
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::SameLine(GroupGap);
}

void WViewportPanelWidget::DrawToolBar()
{
    // At the left what a drag does: the mode, the tool, its axes and its steps
    DrawModes();
    TArray<FUITool> Buttons;
    const TArray<FViewportToolView> Tools = LViewportCommandsLibrary::GetTools(Data);
    for (const FViewportToolView& Tool : Tools)
    {
        Buttons.Add(FUITool(Tool.Tooltip, "", Tool.Icon, Tool.bChosen));
    }
    if (const int32 Pressed = LUILibrary::Tools("Viewport.Tools", Buttons, true); Pressed != IndexNone)
    {
        LViewportLibrary::SetTool(Data, Tools[Pressed].Tool);
    }
    LUILibrary::SameLine(GroupGap);
    const bool bLocal = LViewportLibrary::IsLocalSpace(Data);
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    if (LUILibrary::IconButton(bLocal ? EUIIcon::Box : EUIIcon::Globe,
            bLocal ? "Local axes\nThe gizmo follows the selection's own axes. Click for the world's."
                   : "World axes\nThe gizmo follows the world's axes. Click for the selection's own.",
            bLocal ? Colors.Accent : Colors.TextMuted))
    {
        LViewportLibrary::ToggleSpace(Data);
    }
    LUILibrary::SameLine(GroupGap);
    DrawSnaps();
    DrawViewMenus();
}

void WViewportPanelWidget::DrawSnaps()
{
    // The magnet switches the snap of the tool in use; the arrow opens all three
    const EViewportSnap InUse = LViewportSnapsLibrary::GetSnapOfTool(Data);
    const FViewportSnapView Shown = LViewportSnapsLibrary::Describe(Data, InUse);
    LUILibrary::BeginFramedGroup();
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    if (LUILibrary::IconButton(EUIIcon::Magnet, Shown.Tooltip, Shown.bOn ? Colors.Accent : Colors.TextQuiet))
    {
        LViewportSnapsLibrary::Toggle(Data, InUse);
    }
    LUILibrary::SameLine(0.0f);
    if (LUILibrary::BeginMenuButton("Viewport.Snaps", "", EUIIcon::None, "Snapping\nThe steps in which the gizmo moves, turns and scales."))
    {
        for (const EViewportSnap Snap : LViewportSnapsLibrary::Snaps)
        {
            DrawSnap(Snap);
        }
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::EndFramedGroup(Colors.Field, Colors.Field);
}

void WViewportPanelWidget::DrawSnap(EViewportSnap Snap)
{
    // One line: its switch, then its size between two arrows that go to the next usual one
    const FViewportSnapView View = LViewportSnapsLibrary::Describe(Data, Snap);
    const MUIIdScope Scope(View.Name);
    bool bOn = View.bOn;
    if (LUILibrary::Checkbox(View.Name, bOn))
    {
        LViewportSnapsLibrary::Toggle(Data, Snap);
    }

    // The sizes stand under each other, whatever the names before them
    LUILibrary::SameLine(SnapNameWidth - LUILibrary::MeasureText(View.Name) / LUILibrary::Scaled(1.0f));
    if (LUILibrary::IconButton(EUIIcon::ChevronLeft, "Smaller\nPress [ for the tool in use.", EUIButton::Ghost))
    {
        LViewportSnapsLibrary::SetSize(Data, Editor, Snap, LViewportSnapsLibrary::GetNextSize(View.Sizes, View.Size, false));
    }
    LUILibrary::SameLine(ButtonGap);
    LUILibrary::SetNextWidth(LUILibrary::Scaled(SnapSizeWidth));
    float Size = SnapDraft.IsSet() && DraftedSnap == Snap ? SnapDraft.GetValue() : View.Size;
    FUIDragFloat Options;
    Options.Min = LViewportSnapsLibrary::SmallestSize;
    Options.Speed = View.Sizes[0] * 0.5f;
    Options.Unit = View.Unit;
    Options.Decimals = View.Decimals;
    if (LUILibrary::DragFloat("Size", Size, Options))
    {
        SnapDraft = Size;
        DraftedSnap = Snap;
    }

    // The setting is saved once, when the field is let go
    if (SnapDraft.IsSet() && DraftedSnap == Snap && !LUILibrary::IsFieldChanging())
    {
        LViewportSnapsLibrary::SetSize(Data, Editor, Snap, SnapDraft.GetValue());
        SnapDraft.Reset();
    }
    LUILibrary::SameLine(ButtonGap);
    if (LUILibrary::IconButton(EUIIcon::ChevronRight, "Larger\nPress ] for the tool in use.", EUIButton::Ghost))
    {
        LViewportSnapsLibrary::SetSize(Data, Editor, Snap, LViewportSnapsLibrary::GetNextSize(View.Sizes, View.Size, true));
    }
}

void WViewportPanelWidget::DrawViewMenus()
{
    // At the right how the view looks: from where, with what and in how many panes
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetMenuButtonWidth("", EUIIcon::Video) * 3.0f + LUILibrary::Scaled(ButtonGap) * 2.0f);
    const FString ViewTip = FString::Format("View: {}\n{}", LViewportNavigationLibrary::GetViewLabel(Data), LViewportNavigationLibrary::GetMoveKeys(Data));
    if (LUILibrary::BeginMenuButton("Viewport.ViewSwitch", "", EUIIcon::Video, ViewTip))
    {
        DrawMenu(LViewportMenusLibrary::BuildViewMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }

    // Lit in any mode but the scene's own look, so that nobody forgets that one is on
    const bool bLit = MRenderViewRegistry::Lit.Name.GetText() == LViewportMenusLibrary::GetMode(Editor);
    LUILibrary::SameLine(ButtonGap);
    const FString ShowTip = FString::Format("Show\nWhat the viewport draws, and how. The view mode is {}.", LViewportMenusLibrary::GetModeLabel(Editor));
    if (LUILibrary::BeginMenuButton("Viewport.Show", "", EUIIcon::Eye, ShowTip, !bLit))
    {
        DrawMenu(LViewportMenusLibrary::BuildShowMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::SameLine(ButtonGap);
    if (LUILibrary::BeginMenuButton("Viewport.Layout", "", EUIIcon::LayoutTemplate, "Layout\nSplits the viewport into one, two or four panes."))
    {
        DrawMenu(LViewportMenusLibrary::BuildLayoutMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
}
