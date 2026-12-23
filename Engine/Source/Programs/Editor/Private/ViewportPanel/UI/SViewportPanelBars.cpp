#include "Application/MApplication.h"
#include "Debug/MDebugDraw.h"
#include "EditorRegistries/MEditorModes.h"
#include "MEditor.h"
#include "Modules/MRegistries.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportCommands.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportSnaps.h"
#include "ViewportPanel/UI/SViewportPanel.h"

void SViewportPanel::DrawSceneStrip()
{
    const FSceneStripView Strip = FViewport::GetSceneStrip(Data, Editor);
    if (Strip.Prefab.bShown)
    {
        DrawPrefabStrip(Strip.Prefab);
    }
    if (!Strip.Piloted.IsEmpty())
    {
        DrawPilotStrip(Strip);
    }
}

void SViewportPanel::DrawPrefabStrip(const FPrefabStripView& Prefab)
{
    if (SUI::Button("Show in Content Browser", EUIButton::Ghost))
    {
        (void)Editor.RunCommand("content.browse");
    }
    SUI::Tooltip("Shows the prefab in the Content Browser");
    SUI::SameLine(12.0f);
    if (SUI::ToolButton("Collision", Prefab.bCollision ? EUIIcon::Check : EUIIcon::None,
            Prefab.bCollision ? EUITone::Accent : EUITone::Muted))
    {
        FViewportMenus::ToggleCollision(Editor.GetDebugDraw());
    }
    SUI::Tooltip("Shows the colliders of still and moving bodies, and the triggers");
    SUI::SameLine(2.0f);
    if (SUI::ToolButton("Pivot", Prefab.bPivot ? EUIIcon::Check : EUIIcon::None, Prefab.bPivot ? EUITone::Accent : EUITone::Muted))
    {
        FViewport::TogglePivot(Data);
    }
    SUI::Tooltip("Shows the prefab's origin, where an instance's place is");
    SUI::SameLine(12.0f);
    if (SUI::ToolButton(Prefab.bSimulating ? "Stop" : "Simulate", Prefab.bSimulating ? EUIIcon::Square : EUIIcon::Play,
            Prefab.bSimulating ? EUITone::Warning : EUITone::Ok))
    {
        Editor.RunCommand(Prefab.bSimulating ? "play.stop" : "prefab.simulate");
    }
    SUI::Tooltip(Prefab.bSimulating
            ? "Throws the running copy away"
            : "Runs a copy of the prefab with its physics, flipbooks and behaviors; Stop offers to keep the values you change");
}

void SViewportPanel::DrawPilotStrip(const FSceneStripView& Strip)
{
    SUI::Icon(Strip.PilotedIcon, Strip.PilotedColor);
    SUI::SameLine();
    SUI::TextInFont(FString::Format("Looking through {}", Strip.Piloted), EUIFont::Small, EUITone::Accent);
    SUI::SameLine();
    SUI::TextInFont("moving or zooming the view moves the camera", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Stop Looking Through Camera", EUIButton::Ghost, EUIIcon::X))
    {
        (void)Editor.RunCommand("view.stopPiloting");
    }
    SUI::Tooltip("Stop Looking Through Camera\nGives the viewport back its own view; the camera stays where it is.");
}

void SViewportPanel::DrawModes()
{
    const TArray<const FEditorModeDesc*> Modes =
        Editor.GetApplication().GetRegistries().GetRegistry<MEditorModes>().GetOrdered();
    if (Modes.IsEmpty())
    {
        return;
    }
    const bool bSelects = Editor.GetMode().IsEmpty();
    TArray<FUITool> Buttons;
    Buttons.Add(FUITool("Select Mode", "The viewport only selects and moves", EUIIcon::MousePointer, bSelects));
    for (const FEditorModeDesc* const Desc : Modes)
    {
        FUITool Button(FString::Format("{} Mode", Desc->Name), Desc->Description, Desc->Drawing, Desc->Id == Editor.GetMode());
        Button.Icon = Desc->Icon;
        Buttons.Add(MoveTemp(Button));
    }
    if (const int32 Pressed = SUI::Tools("Viewport.EditorMode", Buttons, true); Pressed != IndexNone)
    {
        Editor.SetMode(Pressed > 0 ? Modes[Pressed - 1]->Id : FName());
    }
    SUI::SameLine(10.0f);
}

void SViewportPanel::DrawToolBar()
{
    DrawModes();

    // The tools, each lit while chosen
    for (const FViewportToolView& Tool : FViewportCommands::GetTools(Data))
    {
        if (SUI::ToolButton("", Tool.Icon, Tool.bChosen ? EUITone::Accent : EUITone::Muted))
        {
            FViewport::SetTool(Data, Tool.Tool);
        }
        SUI::Tooltip(Tool.Tooltip);
        SUI::SameLine(2.0f);
    }
    DrawSnaps();

    // The gizmo's space, and the active pane's view: perspective, or one of the orthographic views
    const bool bLocal = FViewport::IsLocalSpace(Data);
    SUI::SameLine(10.0f);
    if (SUI::ToolButton(bLocal ? "Local" : "World", EUIIcon::Move, bLocal ? EUITone::Accent : EUITone::Muted))
    {
        FViewport::ToggleSpace(Data);
    }
    SUI::Tooltip(FViewport::IsLocalSpace(Data) ? "The gizmo follows the selection's own axes; click for the world's"
                                               : "The gizmo follows the world's axes; click for the selection's own");
    SUI::SameLine(2.0f);
    if (SUI::Button(FViewportNavigation::GetViewLabel(Data), EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Viewport.ViewSwitch");
    }
    SUI::Tooltip(FViewportNavigation::GetMoveKeys(Data));
    if (SUI::BeginPopupMenu("Viewport.ViewSwitch"))
    {
        DrawMenu(FViewportMenus::BuildViewMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    DrawModeBar();
}

void SViewportPanel::DrawSnaps()
{
    // A click switches a snap, a right click opens its sizes
    for (const EViewportSnap Snap : FViewportSnaps::Snaps)
    {
        const FViewportSnapView View = FViewportSnaps::Describe(Data, Snap);
        SUI::SameLine(Snap == EViewportSnap::Location ? 10.0f : 2.0f);
        if (SUI::ToolButton(View.Label, View.Icon, View.bOn ? EUITone::Accent : EUITone::Dim))
        {
            FViewportSnaps::Toggle(Data, Snap);
        }
        if (SUI::WasRightClicked())
        {
            SUI::OpenPopupMenu(View.Id);
        }
        SUI::Tooltip(View.Tooltip);
        if (SUI::BeginPopupMenu(View.Id))
        {
            DrawMenu(FViewportSnaps::BuildMenu(Data, Editor, Snap));
            SUI::EndPopupMenu();
        }
    }
}

void SViewportPanel::DrawModeBar()
{
    // The view modes the bar has, the one on highlighted, each telling its console command
    const TArray<const FDebugCategory*> Modes = FViewportMenus::GetBarModes(Editor.GetDebugDraw());
    const FStringView ModeOn = FViewportMenus::GetMode(Editor);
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
    const FString ShowLabel = FString::Format("Show  {}", SUI::IconText(EUIIcon::ChevronDown));
    const float LayoutWidth = SUI::GetFieldHeight();
    SUI::SameLine();
    SUI::AlignRight(SUI::GetSegmentedWidth(Labels) + SUI::GetButtonWidth(ShowLabel) + LayoutWidth + SUI::GetItemSpacing().X * 2.0f);
    if (SUI::Segmented("Viewport.Mode", Labels, Mode, TipViews) && Modes.IsValidIndex(Mode))
    {
        FViewportMenus::SetMode(Editor, Modes[Mode]->Name.GetText());
    }
    SUI::SameLine();
    if (SUI::Button(ShowLabel, EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Viewport.Show");
    }
    SUI::Tooltip("Show\nOpens a menu of what the viewport draws.");
    if (SUI::BeginPopupMenu("Viewport.Show"))
    {
        DrawMenu(FViewportMenus::BuildShowMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    SUI::SameLine();
    if (SUI::ToolButton("", EUIIcon::Grid, FViewport::GetPaneCount(Data) > 1 ? EUITone::Accent : EUITone::Muted, LayoutWidth))
    {
        SUI::OpenPopupMenu("Viewport.Layout");
    }
    SUI::Tooltip("Layout\nSplits the viewport into one, two or four panes.");
    if (SUI::BeginPopupMenu("Viewport.Layout"))
    {
        DrawMenu(FViewportMenus::BuildLayoutMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
}
