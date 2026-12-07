#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportCommands.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The width of a closable tab's ×, in unscaled pixels
static constexpr float TabClosePixels = 18.0f;

void SViewportPanel::DrawSceneStrip()
{
    const FSceneStripView Strip = FViewport::GetSceneStrip(Data, Editor);
    DrawDocumentTabs(Strip);

    // A prefab with unsaved changes asks before its tab closes
    const EUIConfirm Answer = SUI::ConfirmDialog("Viewport.CloseDocument",
        FString::Format("Close {} without saving?", FViewport::GetPendingCloseName(Data, Editor)),
        "Its changes are lost. Save All (Ctrl S) keeps them and updates its instances.", "Close", EUIButton::Danger);
    if (Answer != EUIConfirm::Waiting)
    {
        FViewport::ConfirmClose(Data, Editor, Answer == EUIConfirm::Confirmed);
    }
    if (!Strip.Prefab.Path.IsEmpty())
    {
        DrawPrefabStrip(Strip.Prefab);
    }
    if (!Strip.Piloted.IsEmpty())
    {
        DrawPilotStrip(Strip.Piloted);
    }
}

void SViewportPanel::DrawDocumentTabs(const FSceneStripView& Strip)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FString Tooltip;
    {
        const SUICanvas Canvas("SceneStrip", {SUI::GetAvailableSize().X, SUI::Scaled(26.0f)});
        const FVector2 Size = Canvas.GetSize();
        const FVector2 Mouse = Canvas.GetMousePosition();
        Canvas.FillRect({0.0f, 0.0f}, Size, Colors.Base);
        Canvas.Line({0.0f, Size.Y - 0.5f}, {Size.X, Size.Y - 0.5f}, Colors.LineSoft);
        float Left = 0.0f;
        for (int32 Index = 0; Index < Strip.Tabs.Num(); ++Index)
        {
            Left += DrawDocumentTab(Canvas, Strip.Tabs[Index], Index, Left, Tooltip);
        }

        // Then + opens another scene
        const bool bOverPlus = Canvas.IsHovered() && Mouse.X > Left && Mouse.X < Left + SUI::Scaled(28.0f);
        Canvas.Text({Left + SUI::Scaled(10.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f}, "+",
            bOverPlus ? Colors.Text : Colors.TextMuted);
        if (bOverPlus)
        {
            Tooltip = "Open another scene";
        }
        if (Canvas.WasClicked() && bOverPlus && Strip.bCanOpenOther)
        {
            FViewport::OpenOtherScene(Editor);
        }
    }
    SUI::Tooltip(Tooltip);
}

float SViewportPanel::DrawDocumentTab(const SUICanvas& Canvas, const FDocumentTabView& Tab, int32 Index, float Left, FString& OutTooltip)
{
    // An icon, the name and how the view sees it, the changed mark, and × on a closable tab
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    const float CloseWidth = SUI::Scaled(TabClosePixels);
    const float Width = SUI::MeasureText(Tab.Name) + SUI::MeasureText(Tab.Kind, EUIFont::Small) + SUI::Scaled(46.0f)
        + (Tab.bCanClose ? CloseWidth : 0.0f);
    const bool bHovered = Canvas.IsHovered() && Mouse.X >= Left && Mouse.X < Left + Width;
    Canvas.FillRect({Left, 0.0f}, {Left + Width, Size.Y}, Tab.bActive ? Colors.Panel : (bHovered ? Colors.Hover : Colors.Base));
    if (Tab.bActive)
    {
        Canvas.FillRect({Left, 0.0f}, {Left + Width, SUI::Scaled(2.0f)}, Colors.Accent);
    }
    if (Tab.bUnsaved)
    {
        Canvas.FillCircle({Left + SUI::Scaled(4.0f), Size.Y * 0.5f}, SUI::Scaled(2.5f), Colors.Accent);
    }
    Canvas.Line({Left + Width - 0.5f, SUI::Scaled(5.0f)}, {Left + Width - 0.5f, Size.Y - SUI::Scaled(5.0f)}, Colors.LineSoft);
    Canvas.Text({Left + SUI::Scaled(10.0f), TextTop}, SUI::IconText(Tab.bCanClose ? EUIIcon::Prefab : EUIIcon::Scene),
        Tab.bActive ? Colors.TextMuted : Colors.TextFaint);
    Canvas.Text({Left + SUI::Scaled(28.0f), TextTop}, Tab.Name, Tab.bActive ? Colors.Text : Colors.TextMuted);
    {
        const SUIFontScope Font(EUIFont::Small);
        const float SmallTop = (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
        Canvas.Text({Left + SUI::Scaled(34.0f) + SUI::MeasureText(Tab.Name, EUIFont::Text), SmallTop}, Tab.Kind, Colors.TextQuiet);
    }
    const bool bOverClose = Tab.bCanClose && bHovered && Mouse.X >= Left + Width - CloseWidth - SUI::Scaled(4.0f);
    if (Tab.bCanClose)
    {
        Canvas.Text({Left + Width - CloseWidth, TextTop}, "\xC3\x97", bOverClose ? Colors.Text : Colors.TextFaint);
    }
    if (!bHovered)
    {
        return Width;
    }
    OutTooltip = Tab.Tooltip;
    if (Canvas.WasClicked() && bOverClose && FViewport::RequestClose(Data, Editor, Index))
    {
        SUI::OpenConfirm("Viewport.CloseDocument");
    }
    else if (Canvas.WasClicked() && !bOverClose)
    {
        FViewport::ActivateDocument(Editor, Index);
    }
    return Width;
}

void SViewportPanel::DrawPrefabStrip(const FPrefabStripView& Prefab)
{
    SUI::Icon(EUIIcon::Prefab, EUITone::Prefab);
    SUI::SameLine();
    SUI::TextInFont("Prefab", EUIFont::Small, EUITone::Muted);
    SUI::SameLine();
    SUI::TextInFont(Prefab.Path, EUIFont::MonoSmall);
    SUI::SameLine();
    SUI::TextInFont(Prefab.Id, EUIFont::MonoSmall, EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Browse", EUIButton::Ghost, EUIIcon::FolderOpen))
    {
        FViewport::BrowseToPrefab(Editor);
    }
    SUI::Tooltip("Shows the prefab in the Content Browser");
    SUI::SameLine(12.0f);
    if (SUI::ToolButton("Collision", Prefab.bCollision ? EUIIcon::Check : EUIIcon::None,
            Prefab.bCollision ? EUITone::Accent : EUITone::Muted))
    {
        FViewportMenus::ToggleCollision(Editor);
    }
    SUI::Tooltip("Shows the colliders of still and moving bodies, and the triggers");
    SUI::SameLine(2.0f);
    if (SUI::ToolButton("Pivot", Prefab.bPivot ? EUIIcon::Check : EUIIcon::None, Prefab.bPivot ? EUITone::Accent : EUITone::Muted))
    {
        FViewport::TogglePivot(Data);
    }
    SUI::Tooltip("Shows the prefab's origin, where an instance's place is");
    SUI::SameLine(12.0f);
    if (SUI::ToolButton(Prefab.bSimulating ? "Stop" : "Simulate", Prefab.bSimulating ? EUIIcon::Stop : EUIIcon::Play,
            Prefab.bSimulating ? EUITone::Warning : EUITone::Ok))
    {
        Editor.RunCommand(Prefab.bSimulating ? "play.stop" : "prefab.simulate");
    }
    SUI::Tooltip(Prefab.bSimulating
            ? "Throws the running copy away"
            : "Runs a copy of the prefab with its physics, flipbooks and behaviors; edits to the copy are thrown away");
}

void SViewportPanel::DrawPilotStrip(FStringView Piloted)
{
    SUI::Icon(EUIIcon::Entity, EUITone::Accent);
    SUI::SameLine();
    SUI::TextInFont(FString::Format("Piloting {}", Piloted), EUIFont::Small, EUITone::Accent);
    SUI::SameLine();
    SUI::TextInFont("moving or zooming the view moves the camera", EUIFont::Small, EUITone::Faint);
    SUI::SameLine();
    if (SUI::Button("Stop Piloting", EUIButton::Ghost, EUIIcon::Close))
    {
        (void)Editor.RunCommand("view.stopPiloting");
    }
}

void SViewportPanel::DrawToolBar()
{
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
    SUI::Tooltip("Perspective, or a view without perspective along an axis, or the scene's 2D plane");
    if (SUI::BeginPopupMenu("Viewport.ViewSwitch"))
    {
        DrawMenu(FViewportMenus::BuildViewMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    DrawModeBar();
}

void SViewportPanel::DrawSnaps()
{
    struct FSnap
    {
        FStringView Label;
        EUIIcon Icon;
        FStringView Tooltip;
    };
    static constexpr FSnap Snaps[] = {
        {"16", EUIIcon::Grid, "Snap location to a 16 cm grid"},
        {"15\xC2\xB0", EUIIcon::Rotate, "Snap rotation to 15\xC2\xB0"},
        {"0.25", EUIIcon::Scale, "Snap scale to 0.25"},
    };
    int32 Index = 0;
    for (const FSnap& Snap : Snaps)
    {
        SUI::SameLine(Index == 0 ? 10.0f : 2.0f);
        if (SUI::ToolButton(Snap.Label, Snap.Icon, FViewport::IsSnapping(Data, Index) ? EUITone::Accent : EUITone::Dim))
        {
            FViewport::ToggleSnap(Data, Index);
        }
        SUI::Tooltip(Snap.Tooltip);
        ++Index;
    }
}

void SViewportPanel::DrawModeBar()
{
    // The view modes the bar has, the one on highlighted, each telling its console command
    const TArray<const FDebugCategory*> Modes = FViewportMenus::GetBarModes(Editor);
    const FStringView ModeOn = FViewportMenus::GetMode(Editor);
    TArray<FStringView> Labels;
    TArray<FString> Tips;
    int32 Mode = -1;
    for (const FDebugCategory* const Category : Modes)
    {
        Mode = Category->Name.Equals(ModeOn, ECaseSensitivity::Insensitive) ? Labels.Num() : Mode;
        Labels.Add(Category->Label);
        Tips.Add(FString::Format("show {}", Category->Name));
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
        FViewportMenus::SetMode(Editor, Modes[Mode]->Name);
    }
    SUI::SameLine();
    if (SUI::Button(ShowLabel, EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Viewport.Show");
    }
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
    SUI::Tooltip("Layout: one, two or four panes");
    if (SUI::BeginPopupMenu("Viewport.Layout"))
    {
        DrawMenu(FViewportMenus::BuildLayoutMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
}
