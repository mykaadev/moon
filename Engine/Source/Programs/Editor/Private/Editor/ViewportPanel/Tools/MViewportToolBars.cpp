#include "Application/Objects/MApplication.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SceneDialogs/Libraries/LSceneDialogsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportCommandsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"
#include "Editor/ViewportPanel/Tools/MViewportTool.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorModeRegistry.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

void MViewportTool::DrawSceneStrip()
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

void MViewportTool::DrawPrefabStrip(const FPrefabStripView& Prefab)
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

void MViewportTool::DrawPilotStrip(const FSceneStripView& Strip)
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

void MViewportTool::DrawModes()
{
    const TArray<const FEditorModeDesc*> Modes =
        Editor.GetApplication().GetRegistries().GetRegistry<MEditorModeRegistry>().GetOrdered();
    if (Modes.IsEmpty())
    {
        return;
    }
    const bool bSelects = Editor.GetMode().IsEmpty();
    TArray<FUITool> Buttons;
    Buttons.Add(FUITool("Select Mode", "The viewport only selects and moves", EUIIcon::MousePointer, bSelects));
    for (const FEditorModeDesc* const Desc : Modes)
    {
        Buttons.Add(FUITool(FString::Format("{} Mode", Desc->Name), Desc->Description, Desc->Icon, Desc->Id == Editor.GetMode()));
    }
    if (const int32 Pressed = LUILibrary::Tools("Viewport.EditorMode", Buttons, true); Pressed != IndexNone)
    {
        Editor.SetMode(Pressed > 0 ? Modes[Pressed - 1]->Id : FName());
    }
    LUILibrary::SameLine(10.0f);
}

void MViewportTool::DrawToolBar()
{
    DrawModes();

    // The tools, each lit while chosen
    for (const FViewportToolView& Tool : LViewportCommandsLibrary::GetTools(Data))
    {
        if (LUILibrary::ToolButton("", Tool.Icon, Tool.bChosen ? EUITone::Accent : EUITone::Muted))
        {
            LViewportLibrary::SetTool(Data, Tool.Tool);
        }
        LUILibrary::Tooltip(Tool.Tooltip);
        LUILibrary::SameLine(2.0f);
    }
    DrawSnaps();

    // The gizmo's space, and the active pane's view: perspective, or one of the orthographic views
    const bool bLocal = LViewportLibrary::IsLocalSpace(Data);
    LUILibrary::SameLine(10.0f);
    if (LUILibrary::ToolButton(bLocal ? "Local" : "World", EUIIcon::Move, bLocal ? EUITone::Accent : EUITone::Muted))
    {
        LViewportLibrary::ToggleSpace(Data);
    }
    LUILibrary::Tooltip(LViewportLibrary::IsLocalSpace(Data) ? "The gizmo follows the selection's own axes; click for the world's"
                                               : "The gizmo follows the world's axes; click for the selection's own");
    LUILibrary::SameLine(2.0f);
    if (LUILibrary::Button(LViewportNavigationLibrary::GetViewLabel(Data), EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu("Viewport.ViewSwitch");
    }
    LUILibrary::Tooltip(LViewportNavigationLibrary::GetMoveKeys(Data));
    if (LUILibrary::BeginPopupMenu("Viewport.ViewSwitch"))
    {
        DrawMenu(LViewportMenusLibrary::BuildViewMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    DrawModeBar();
}

void MViewportTool::DrawSnaps()
{
    // A click switches a snap, a right click opens its sizes
    for (const EViewportSnap Snap : LViewportSnapsLibrary::Snaps)
    {
        const FViewportSnapView View = LViewportSnapsLibrary::Describe(Data, Snap);
        LUILibrary::SameLine(Snap == EViewportSnap::Location ? 10.0f : 2.0f);
        if (LUILibrary::ToolButton(View.Label, View.Icon, View.bOn ? EUITone::Accent : EUITone::Dim))
        {
            LViewportSnapsLibrary::Toggle(Data, Snap);
        }
        if (LUILibrary::WasRightClicked())
        {
            LUILibrary::OpenPopupMenu(View.Id);
        }
        LUILibrary::Tooltip(View.Tooltip);
        if (LUILibrary::BeginPopupMenu(View.Id))
        {
            DrawMenu(LViewportSnapsLibrary::BuildMenu(Data, Editor, Snap));
            LUILibrary::EndPopupMenu();
        }
    }
}

void MViewportTool::DrawModeBar()
{
    // The view modes the bar has, the one on highlighted, each telling its console command
    const TArray<const FDebugCategory*> Modes = LViewportMenusLibrary::GetBarModes(Editor.GetDebugDraw());
    const FStringView ModeOn = LViewportMenusLibrary::GetMode(Editor);
    TArray<FStringView> Labels;
    TArray<FString> Tips;
    int32 Mode = -1;
    for (const FDebugCategory* const Category : Modes)
    {
        Mode = Category->Name == FName::FromRuntime(ModeOn) ? Labels.Num() : Mode;
        Labels.Add(Category->Label);
        Tips.Add(FString::Format("{}\nDraws the view in this mode; the command bar runs it as show {}", Category->Label, Category->Name.GetText()));
    }
    TArray<FStringView> TipViews;
    for (const FString& Tip : Tips)
    {
        TipViews.Add(Tip);
    }

    // Right-aligned with the Show menu and the layout button after them
    const FString ShowLabel = FString::Format("Show  {}", LUILibrary::IconText(EUIIcon::ChevronDown));
    const float LayoutWidth = LUILibrary::GetFieldHeight();
    LUILibrary::SameLine();
    LUILibrary::AlignRight(LUILibrary::GetSegmentedWidth(Labels) + LUILibrary::GetButtonWidth(ShowLabel) + LayoutWidth + LUILibrary::GetItemSpacing().X * 2.0f);
    if (LUILibrary::Segmented("Viewport.Mode", Labels, Mode, TipViews) && Modes.IsValidIndex(Mode))
    {
        LViewportMenusLibrary::SetMode(Editor, Modes[Mode]->Name.GetText());
    }
    LUILibrary::SameLine();
    if (LUILibrary::Button(ShowLabel, EUIButton::Ghost))
    {
        LUILibrary::OpenPopupMenu("Viewport.Show");
    }
    LUILibrary::Tooltip("Show\nOpens a menu of what the viewport draws.");
    if (LUILibrary::BeginPopupMenu("Viewport.Show"))
    {
        DrawMenu(LViewportMenusLibrary::BuildShowMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    LUILibrary::SameLine();
    if (LUILibrary::ToolButton("", EUIIcon::Grid, LViewportLibrary::GetPaneCount(Data) > 1 ? EUITone::Accent : EUITone::Muted, LayoutWidth))
    {
        LUILibrary::OpenPopupMenu("Viewport.Layout");
    }
    LUILibrary::Tooltip("Layout\nSplits the viewport into one, two or four panes.");
    if (LUILibrary::BeginPopupMenu("Viewport.Layout"))
    {
        DrawMenu(LViewportMenusLibrary::BuildLayoutMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
}
