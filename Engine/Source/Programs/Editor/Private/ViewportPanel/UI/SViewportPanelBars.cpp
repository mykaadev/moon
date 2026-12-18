#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportCommands.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportSnaps.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The width of a closable tab's ×, in unscaled pixels
static constexpr float TabClosePixels = 18.0f;

// The width of the + after the tabs, in unscaled pixels
static constexpr float PlusPixels = 28.0f;

void SViewportPanel::DrawSceneStrip()
{
    const FSceneStripView Strip = FViewport::GetSceneStrip(Data, Editor);
    DrawDocumentTabs(Strip);

    if (Strip.Prefab.bShown)
    {
        DrawPrefabStrip(Strip.Prefab);
    }
    if (!Strip.Piloted.IsEmpty())
    {
        DrawPilotStrip(Strip);
    }
}

void SViewportPanel::DrawDocumentTabs(const FSceneStripView& Strip)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FString Tooltip;
    {
        const SUICanvas Canvas("SceneStrip", FVector2(SUI::GetAvailableSize().X, SUI::Scaled(26.0f)));
        const FVector2 Size = Canvas.GetSize();
        const FVector2 Mouse = Canvas.GetMousePosition();
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Base);
        Canvas.Line(FVector2(0.0f, Size.Y - 0.5f), FVector2(Size.X, Size.Y - 0.5f), Colors.LineSoft);

        // The tabs keep room for + after them, and scroll with the wheel when they need more
        TArray<float> Widths;
        int32 Active = IndexNone;
        for (const FDocumentTabView& Tab : Strip.Tabs)
        {
            Active = Tab.bActive ? Widths.Num() : Active;
            Widths.Add(GetTabWidth(Tab));
        }
        const float Room = FMath::Max(Size.X - SUI::Scaled(PlusPixels), 0.0f);
        const float End = FViewport::ScrollTabs(Data, Widths, Active, Room, Canvas.GetWheel());
        float Left = -Data.TabScroll;
        for (int32 Index = 0; Index < Strip.Tabs.Num(); ++Index)
        {
            const float Right = Left + Widths[Index];
            if (Right > 0.0f && Left < End)
            {
                const bool bHovered = Canvas.IsHovered() && Mouse.X >= Left && Mouse.X < FMath::Min(Right, End);
                DrawDocumentTab(Canvas, Strip.Tabs[Index], Index, Left, Widths[Index], bHovered);
                Tooltip = bHovered ? Strip.Tabs[Index].Tooltip : Tooltip;
            }
            Left = Right;
        }

        // Then + opens another scene, over the tabs that do not fit
        const bool bOverPlus = Canvas.IsHovered() && Mouse.X > End && Mouse.X < End + SUI::Scaled(PlusPixels);
        Canvas.FillRect(FVector2(End, 0.0f), FVector2(Size.X, Size.Y - 1.0f), Colors.Base);
        Canvas.Text(FVector2(End + SUI::Scaled(10.0f), (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f), "+",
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

float SViewportPanel::GetTabWidth(const FDocumentTabView& Tab)
{
    return SUI::MeasureText(Tab.Name) + SUI::Scaled(Tab.bCanClose ? 40.0f + TabClosePixels : 40.0f);
}

void SViewportPanel::DrawDocumentTab(
    const SUICanvas& Canvas, const FDocumentTabView& Tab, int32 Index, float Left, float Width, bool bHovered)
{
    // An icon, the name, the unsaved mark, and × on a closable tab
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Size = Canvas.GetSize();
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
    const float CloseWidth = SUI::Scaled(TabClosePixels);
    Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Left + Width, Size.Y),
        Tab.bActive ? Colors.Panel : (bHovered ? Colors.Hover : Colors.Base));
    if (Tab.bActive)
    {
        Canvas.FillRect(FVector2(Left, 0.0f), FVector2(Left + Width, SUI::Scaled(2.0f)), Colors.Accent);
    }
    if (Tab.bUnsaved)
    {
        Canvas.FillCircle(FVector2(Left + SUI::Scaled(4.0f), Size.Y * 0.5f), SUI::Scaled(2.5f), Colors.Accent);
    }
    Canvas.Line(FVector2(Left + Width - 0.5f, SUI::Scaled(5.0f)),
        FVector2(Left + Width - 0.5f, Size.Y - SUI::Scaled(5.0f)), Colors.LineSoft);
    const FColor TypeColor = Tab.bCanClose ? Colors.Code : Colors.TypeScene;
    Canvas.Text(FVector2(Left + SUI::Scaled(10.0f), TextTop), SUI::IconText(Tab.bCanClose ? EUIIcon::Layers : EUIIcon::Map),
        Tab.bActive ? TypeColor : FColor::Lerp(Colors.Base, TypeColor, 0.6f));
    Canvas.Text(FVector2(Left + SUI::Scaled(28.0f), TextTop), Tab.Name, Tab.bActive ? Colors.Text : Colors.TextMuted);
    const bool bOverClose = Tab.bCanClose && bHovered && Mouse.X >= Left + Width - CloseWidth - SUI::Scaled(4.0f);
    if (Tab.bCanClose)
    {
        Canvas.Text(FVector2(Left + Width - CloseWidth, TextTop), "\xC3\x97", bOverClose ? Colors.Text : Colors.TextFaint);
    }
    if (!bHovered)
    {
        return;
    }
    if ((Canvas.WasClicked() && bOverClose) || (Canvas.WasMiddleClicked() && Tab.bCanClose))
    {
        FSceneDialogs::CloseTab(Editor, Index);
    }
    else if (Canvas.WasClicked())
    {
        FViewport::ActivateDocument(Editor, Index);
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
