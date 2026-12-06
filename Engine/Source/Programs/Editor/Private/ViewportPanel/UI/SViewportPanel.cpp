#include "ViewportPanel/UI/SViewportPanel.h"

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Assets/MAssetManager.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/UI/SMenuList.h"
#include "MEditor.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/UI/SViewOverlay.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "UI/Widgets/SUIPainter.h"
#include "UI/MUIContext.h"
#include "ViewportPanel/Library/FViewport.h"
#include "Debug/MDebugDraw.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "World/Data/FRenderFrame.h"
#include "World/Library/FRenderFrames.h"
#include "Rendering/MStaticMesh.h"
#include "World/MWorldRenderer.h"

// The navigation disc in the bottom-left corner: its radius, and its distance from the edges, in unscaled pixels
static constexpr float NavigationRadius = 45.0f;
static constexpr float NavigationMargin = 6.0f;

SViewportPanel::SViewportPanel(MEditor& InEditor)
    : Editor(InEditor)
{
}

SViewportPanel::~SViewportPanel() = default;

void SViewportPanel::Start()
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetAssets());
    EditRenderer = MakeUnique<MWorldRenderer>(Application.GetAssets());
    EditRenderer->SetEditRules([this](MEntity Entity) { return !Editor.IsPlaying() && Editor.IsHiddenInEditor(Entity); }, true);
    FViewport::Start(Data, Editor);
    Application.GetUI().GetPanels().Register({
        .Id = FString(FViewport::PanelId),
        .OldIds = {"Level.Viewport"},
        .Title = "Viewport",
        .Group = "Scene",
        .Icon = EUIIcon::Scene,
        .DefaultDock = EUIDock::Center,
        .bOpenByDefault = true,
        .bCanClose = false,
        .bPassesKeys = true,
        .Draw = [this]()
        {
            Draw();
        },
    });
}

void SViewportPanel::Stop()
{
    FViewport::Stop(Editor);
    Editor.GetApplication().GetUI().GetPanels().Unregister(FViewport::PanelId);
    Pictures.Clear();
    WorldRenderer.Reset();
    EditRenderer.Reset();
}

FVector SViewportPanel::GetViewCenter() const
{
    return FViewport::GetViewCenter(Data);
}

void SViewportPanel::SetTool(EViewportTool Tool)
{
    FViewport::SetTool(Data, Tool);
}

void SViewportPanel::SetView(EEditorView View)
{
    Data.View.SwitchView(View, Data.PictureSize);
}

void SViewportPanel::DrawMenu(const TArray<FMenuItem>& Items)
{
    const FMenuChoice Choice = SMenuList::Draw(Items);
    if (!Choice.IsSet())
    {
        return;
    }
    const FMenus::FRunResult Result = FViewport::RunMenuItem(Data, Editor, Items[Choice.Index], Choice);
    if (!Result.Message.IsEmpty())
    {
        SUI::Notify(Result.Kind, Result.Message);
    }
}

void SViewportPanel::Draw()
{
    DrawSceneStrip();
    DrawToolBar();

    // The panes in a row or a grid; the game, through its camera, takes the whole panel in the active pane
    const int32 Count = Editor.IsViewingGame() ? 1 : FViewport::GetPaneCount(Data);
    const FVector2 Room = SUI::GetAvailableSize();
    const float Gap = SUI::Scaled(2.0f);
    const int32 Columns = Count >= 2 ? 2 : 1;
    const int32 Rows = Count >= 4 ? 2 : 1;
    const FVector2 PaneSize{FMath::Floor((Room.X - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns)), FMath::Floor((Room.Y - Gap * static_cast<float>(Rows - 1)) / static_cast<float>(Rows))};
    DrawnPanes.SetNum(0);
    bool bOpenMenu = false;
    for (int32 Place = 0; Place < Count; ++Place)
    {
        if (Place % Columns != 0)
        {
            SUI::SameLine(Gap);
        }
        else if (Place > 0)
        {
            SUI::Space(Gap);
        }
        const int32 Index = Count == 1 ? Data.ActivePane : Place;
        bOpenMenu = DrawPane(Index, PaneSize, Count > 1) || bOpenMenu;
        DrawnPanes.Add(Index);
    }
    FViewport::SelectPane(Data, Data.ActivePane);

    // The right-click menu acts on the active pane
    if (bOpenMenu)
    {
        SUI::OpenPopupMenu("Viewport.Context");
    }
    if (SUI::BeginPopupMenu("Viewport.Context"))
    {
        DrawMenu(FViewport::BuildContextMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
}

bool SViewportPanel::DrawPane(int32 Index, FVector2 Size, bool bSplit)
{
    // The picture, then what lies over it
    FViewport::SelectPane(Data, Index);
    const SUICanvas Canvas(FString::Format("Picture{}", Index), Size);
    FViewport::BeginFrame(Data, Editor, Size, SUI::GetPixelDensity());
    if (Pictures.IsValidIndex(Index) && Pictures[Index].IsValid())
    {
        Canvas.Image(Pictures[Index]->GetUITextureId(), FVector2::Zero(), Size);
    }

    // The game through its camera; or the editor's view, of the play world too while ejected
    const bool bViewingGame = Editor.IsViewingGame();
    if (!bViewingGame)
    {
        DrawOverlays(Canvas);

        // The view mode's legend
        const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>();
        if (const FDebugCategory* const Mode = Debug != nullptr ? Debug->FindCategory(Debug->GetMode()) : nullptr)
        {
            // Above the navigation disc and the line of hints beside it
            const float Footer = SUI::Scaled(NavigationMargin * 2.0f + NavigationRadius * 2.0f);
            SUIPainter Painter(Canvas.GetOrigin(), {Size.X, FMath::Max(Size.Y - Footer, 0.0f)}, EUIPainterLayer::CurrentPanel);
            SViewOverlay::DrawLegend(Painter, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Mode);
        }
    }
    else
    {
        SUIPainter Painter(Canvas.GetOrigin(), Size, EUIPainterLayer::CurrentPanel);
        const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>();
        const FUIFont Font = Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall);
        if (Debug != nullptr && Data.bPlayCameraShown)
        {
            MWorldRenderer::DrawDebugTexts(Debug->GetShapes(), Data.PlayView, Painter, Font);
        }
        Editor.GetGame()->OnDrawUI(Painter, Data.PlayView);

        // The view tools over the game's own UI, so its hints never hide them: the view mode's
        // legend, and the brightness under the mouse, which the next picture reads in the modes that keep the scene's light
        if (Debug != nullptr && Data.bPlayCameraShown)
        {
            if (const FDebugCategory* const Mode = Debug->FindCategory(Debug->GetMode()))
            {
                SViewOverlay::DrawLegend(Painter, Font, *Mode);
            }
            const FVector2 Mouse = Canvas.GetMousePosition();
            const bool bProbing = Debug->IsShown(FRenderViews::ProbeCategory) && Canvas.IsHovered();
            const bool bLight = FRenderViews::HasSceneLight(FRenderViews::FindMode(Debug->GetMode()));
            Data.ProbePixel = bProbing && bLight ? TOptional<FVector2>(Mouse * SUI::GetPixelDensity()) : TOptional<FVector2>();
            const TOptional<FLightProbe> Probe = Data.ProbePixel.IsSet() && Pictures.IsValidIndex(Index) && Pictures[Index].IsValid() ? Editor.GetApplication().GetRenderer().GetLightProbe(Pictures[Index].Get()) : TOptional<FLightProbe>();
            if (bProbing && (Probe.IsSet() || !bLight))
            {
                SViewOverlay::DrawProbe(Painter, Font, Mouse, Probe);
            }
        }
    }
    if (Editor.IsPlaying())
    {
        DrawPlayOverlay(Canvas, Size);
    }

    // An asset dragged from the Content Browser: each pane that can place it is outlined, and the
    // one under the mouse says what letting go does
    if (const TOptional<FString> Dragged = SUI::GetDragged(FAssetPlacement::DragType); Dragged.IsSet())
    {
        const FString Action = FViewport::DescribeDrop(Data, Editor, Dragged.GetValue());
        const FUIDrop Drop = Action.IsEmpty() ? FUIDrop() : Canvas.GetDrop(FAssetPlacement::DragType, true);
        if (Drop.bOver)
        {
            FViewport::UpdateDropPreview(Data, Editor, Drop.Payload, Canvas.GetMousePosition());
        }
        else if (Data.DropPreviewPane == Index)
        {
            FViewport::EndDropPreview(Data);
        }
        if (!Action.IsEmpty())
        {
            const FUIColors& Colors = SUI::GetStyle().Colors;
            Canvas.StrokeRect({1.0f, 1.0f}, Size - FVector2{1.0f, 1.0f}, Drop.bOver ? Colors.Accent : Colors.Accent.WithAlpha(110), Drop.bOver ? 2.0f : 1.0f);
            if (Drop.bOver)
            {
                // A pill at the top of the pane says what letting go does
                Canvas.FillRect({0.0f, 0.0f}, Size, Colors.Accent.WithAlpha(18));
                const float Padding = SUI::Scaled(10.0f);
                const float PillWidth = SUI::MeasureText(Action, EUIFont::Text) + Padding * 2.0f;
                const float PillHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::Scaled(8.0f);
                const FVector2 PillMin{(Size.X - PillWidth) * 0.5f, SUI::Scaled(12.0f)};
                Canvas.FillRect(PillMin, PillMin + FVector2{PillWidth, PillHeight}, Colors.Accent, PillHeight * 0.5f);
                Canvas.Text({PillMin.X + Padding, PillMin.Y + SUI::Scaled(4.0f)}, Action, Colors.Base);
            }
        }
        if (Drop.bDropped)
        {
            FViewport::EndDropPreview(Data);
            FViewport::ActivatePane(Data, Index);
            FViewport::Drop(Data, Editor, Drop.Payload, Canvas.GetMousePosition());
        }
    }
    else if (Data.DropPreview.IsValid())
    {
        FViewport::EndDropPreview(Data);
    }

    // A press, or the wheel, makes the pane under the mouse the active one, which takes the mouse's work and the keys
    if (Canvas.WasPressed() || (Canvas.IsHovered() && Canvas.GetWheel() != 0.0f))
    {
        FViewport::ActivatePane(Data, Index);
    }
    if (bSplit && Index == Data.ActivePane && !Editor.IsPlaying())
    {
        Canvas.StrokeRect({0.5f, 0.5f}, Size - FVector2{0.5f, 0.5f}, SUI::GetStyle().Colors.Accent, 1.0f);
    }

    // The gizmo takes the mouse first, then the navigation gizmo, then the camera and the selection
    const bool bOverNavigation = !bViewingGame && DrawNavigation(Canvas, Size);
    if (Index != Data.ActivePane)
    {
        return false;
    }
    const FViewportInput Input{
        .Mouse = Canvas.GetMousePosition(),
        .Delta = Canvas.GetMouseDelta(),
        .Wheel = Canvas.GetWheel(),
        .bClicked = Canvas.WasClicked(),
        .bRightClicked = Canvas.WasRightClicked(),
        .bDraggingLeft = Canvas.IsDragging(EUIMouseButton::Left),
        .bDraggingRight = Canvas.IsDragging(EUIMouseButton::Right),
        .bDraggingMiddle = Canvas.IsDragging(EUIMouseButton::Middle),
        .bCtrl = SUI::IsCtrlDown(),
        .bAlt = SUI::IsAltDown(),
    };
    const bool bDragging = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle;

    // While a button holds the picture, its keys fly or do nothing rather than run commands
    if (bDragging && !bViewingGame)
    {
        Editor.HoldShortcuts();
    }
    const bool bOpenMenu = FViewport::HandleInput(Data, Editor, Input, bOverNavigation);
    FViewportEdits::UpdatePilot(Data, Editor, bDragging || Input.Wheel != 0.0f);
    return bOpenMenu;
}

void SViewportPanel::DrawSceneStrip()
{
    // A tab for each open document: an icon, the name and how the view sees it, the changed mark, and × on a prefab's tab; then + opens another scene
    const FSceneStripView Strip = FViewport::GetSceneStrip(Data, Editor);
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Height = SUI::Scaled(26.0f);
    FString HoveredTooltip;
    {
        const SUICanvas Canvas("SceneStrip", {SUI::GetAvailableSize().X, Height});
        const FVector2 Size = Canvas.GetSize();
        const FVector2 Mouse = Canvas.GetMousePosition();
        const float TextTop = (Size.Y - SUI::GetLineHeight(EUIFont::Text)) * 0.5f;
        const float SmallTop = (Size.Y - SUI::GetLineHeight(EUIFont::Small)) * 0.5f;
        const float CloseWidth = SUI::Scaled(18.0f);
        Canvas.FillRect({0.0f, 0.0f}, Size, Colors.Base);
        Canvas.Line({0.0f, Size.Y - 0.5f}, {Size.X, Size.Y - 0.5f}, Colors.LineSoft);
        float Left = 0.0f;
        for (int32 Index = 0; Index < Strip.Tabs.Num(); ++Index)
        {
            const FDocumentTabView& Tab = Strip.Tabs[Index];
            const float Width = SUI::MeasureText(Tab.Name) + SUI::MeasureText(Tab.Kind, EUIFont::Small) + SUI::Scaled(46.0f) + (Tab.bCanClose ? CloseWidth : 0.0f);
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
            Canvas.Text({Left + SUI::Scaled(10.0f), TextTop}, SUI::IconText(Tab.bCanClose ? EUIIcon::Prefab : EUIIcon::Scene), Tab.bActive ? Colors.TextMuted : Colors.TextFaint);
            Canvas.Text({Left + SUI::Scaled(28.0f), TextTop}, Tab.Name, Tab.bActive ? Colors.Text : Colors.TextMuted);
            {
                const SUIFontScope Font(EUIFont::Small);
                Canvas.Text({Left + SUI::Scaled(34.0f) + SUI::MeasureText(Tab.Name, EUIFont::Text), SmallTop}, Tab.Kind, Colors.TextQuiet);
            }
            const bool bOverClose = Tab.bCanClose && bHovered && Mouse.X >= Left + Width - CloseWidth - SUI::Scaled(4.0f);
            if (Tab.bCanClose)
            {
                Canvas.Text({Left + Width - CloseWidth, TextTop}, "\xC3\x97", bOverClose ? Colors.Text : Colors.TextFaint);
            }
            if (bHovered)
            {
                HoveredTooltip = Tab.Tooltip;
            }
            if (bHovered && Canvas.WasClicked())
            {
                if (bOverClose)
                {
                    if (FViewport::RequestClose(Data, Editor, Index))
                    {
                        SUI::OpenConfirm("Viewport.CloseDocument");
                    }
                }
                else
                {
                    FViewport::ActivateDocument(Editor, Index);
                }
            }
            Left += Width;
        }
        const bool bOverPlus = Canvas.IsHovered() && Mouse.X > Left && Mouse.X < Left + SUI::Scaled(28.0f);
        Canvas.Text({Left + SUI::Scaled(10.0f), TextTop}, "+", bOverPlus ? Colors.Text : Colors.TextMuted);
        if (bOverPlus)
        {
            HoveredTooltip = "Open another scene";
        }
        if (Canvas.WasClicked() && bOverPlus && Strip.bCanOpenOther)
        {
            FViewport::OpenOtherScene(Editor);
        }
    }
    SUI::Tooltip(HoveredTooltip);

    // A prefab with unsaved changes asks before its tab closes
    const EUIConfirm Answer = SUI::ConfirmDialog("Viewport.CloseDocument", FString::Format("Close {} without saving?", FViewport::GetPendingCloseName(Data, Editor)),
        "Its changes are lost. Save All (Ctrl S) keeps them and updates its instances.", "Close", EUIButton::Danger);
    if (Answer != EUIConfirm::Waiting)
    {
        FViewport::ConfirmClose(Data, Editor, Answer == EUIConfirm::Confirmed);
    }
    if (!Strip.Prefab.Path.IsEmpty())
    {
        DrawPrefabStrip(Strip.Prefab);
    }

    // While piloting, which camera moves with the view, and the way out
    if (!Strip.Piloted.IsEmpty())
    {
        SUI::Icon(EUIIcon::Entity, EUITone::Accent);
        SUI::SameLine();
        SUI::TextInFont(FString::Format("Piloting {}", Strip.Piloted), EUIFont::Small, EUITone::Accent);
        SUI::SameLine();
        SUI::TextInFont("moving or zooming the view moves the camera", EUIFont::Small, EUITone::Faint);
        SUI::SameLine();
        if (SUI::Button("Stop Piloting", EUIButton::Ghost, EUIIcon::Close))
        {
            (void)Editor.RunCommand("view.stopPiloting");
        }
    }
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
    if (SUI::ToolButton("Collision", Prefab.bCollision ? EUIIcon::Check : EUIIcon::None, Prefab.bCollision ? EUITone::Accent : EUITone::Muted))
    {
        FViewport::ToggleCollision(Editor);
    }
    SUI::Tooltip("Shows the colliders of still and moving bodies, and the triggers");
    SUI::SameLine(2.0f);
    if (SUI::ToolButton("Pivot", Prefab.bPivot ? EUIIcon::Check : EUIIcon::None, Prefab.bPivot ? EUITone::Accent : EUITone::Muted))
    {
        FViewport::TogglePivot(Data);
    }
    SUI::Tooltip("Shows the prefab's origin, where an instance's place is");
    SUI::SameLine(12.0f);
    if (SUI::ToolButton(Prefab.bSimulating ? "Stop" : "Simulate", Prefab.bSimulating ? EUIIcon::Stop : EUIIcon::Play, Prefab.bSimulating ? EUITone::Warning : EUITone::Ok))
    {
        Editor.RunCommand(Prefab.bSimulating ? "play.stop" : "prefab.simulate");
    }
    SUI::Tooltip(Prefab.bSimulating ? "Throws the running copy away" : "Runs a copy of the prefab with its physics, flipbooks and behaviors; edits to the copy are thrown away");
}

void SViewportPanel::DrawToolBar()
{
    // The tools, each lit while chosen
    for (const FViewportToolView& Tool : FViewport::GetTools(Data))
    {
        if (SUI::ToolButton("", Tool.Icon, Tool.bChosen ? EUITone::Accent : EUITone::Muted))
        {
            FViewport::SetTool(Data, Tool.Tool);
        }
        SUI::Tooltip(Tool.Tooltip);
        SUI::SameLine(2.0f);
    }

    // The snaps
    struct FSnap
    {
        FStringView Label;
        EUIIcon Icon;
        FStringView Tooltip;
    };
    static constexpr FSnap Snaps[] = {{"16", EUIIcon::Grid, "Snap location to a 16 cm grid"}, {"15\xC2\xB0", EUIIcon::Rotate, "Snap rotation to 15\xC2\xB0"}, {"0.25", EUIIcon::Scale, "Snap scale to 0.25"}};
    SUI::SameLine(10.0f);
    for (int32 Index = 0; Index < 3; ++Index)
    {
        if (Index > 0)
        {
            SUI::SameLine(2.0f);
        }
        if (SUI::ToolButton(Snaps[Index].Label, Snaps[Index].Icon, FViewport::IsSnapping(Data, Index) ? EUITone::Accent : EUITone::Dim))
        {
            FViewport::ToggleSnap(Data, Index);
        }
        SUI::Tooltip(Snaps[Index].Tooltip);
    }

    // The gizmo's space, and the active pane's view: perspective, or one of the orthographic views
    SUI::SameLine(10.0f);
    if (SUI::ToolButton(FViewport::IsLocalSpace(Data) ? "Local" : "World", EUIIcon::Move, FViewport::IsLocalSpace(Data) ? EUITone::Accent : EUITone::Muted))
    {
        FViewport::ToggleSpace(Data);
    }
    SUI::Tooltip(FViewport::IsLocalSpace(Data) ? "The gizmo follows the selection's own axes; click for the world's" : "The gizmo follows the world's axes; click for the selection's own");
    SUI::SameLine(2.0f);
    if (SUI::Button(FViewportNavigation::GetViewLabel(Data), EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Viewport.ViewSwitch");
    }
    SUI::Tooltip("Perspective, or a view without perspective along an axis, or the scene's 2D plane");
    if (SUI::BeginPopupMenu("Viewport.ViewSwitch"))
    {
        DrawMenu(FViewport::BuildViewMenu(Data));
        SUI::EndPopupMenu();
    }

    // At the end: the view modes, the one on highlighted when the bar has it, and the Show menu
    const TArray<const FDebugCategory*> Modes = FViewport::GetBarModes(Editor);
    const FStringView ModeOn = FViewport::GetMode(Editor);
    TArray<FStringView> ModeLabels;
    TArray<FString> ModeTips;
    int32 Mode = -1;
    for (const FDebugCategory* const Category : Modes)
    {
        Mode = Category->Name.Equals(ModeOn, ECaseSensitivity::Insensitive) ? ModeLabels.Num() : Mode;
        ModeLabels.Add(Category->Label);
        ModeTips.Add(FString::Format("show {}", Category->Name));
    }
    TArray<FStringView> ModeTipViews;
    for (const FString& Tip : ModeTips)
    {
        ModeTipViews.Add(Tip);
    }
    const float ModesWidth = SUI::GetSegmentedWidth(ModeLabels);
    const FString ShowLabel = FString::Format("Show  {}", SUI::IconText(EUIIcon::ChevronDown));
    SUI::SameLine();
    const float LayoutWidth = SUI::GetFieldHeight();
    SUI::AlignRight(ModesWidth + SUI::GetButtonWidth(ShowLabel) + LayoutWidth + SUI::GetItemSpacing().X * 2.0f);
    if (SUI::Segmented("Viewport.Mode", ModeLabels, Mode, ModeTipViews) && Modes.IsValidIndex(Mode))
    {
        FViewport::SetMode(Editor, Modes[Mode]->Name);
    }
    SUI::SameLine();
    if (SUI::Button(ShowLabel, EUIButton::Ghost))
    {
        SUI::OpenPopupMenu("Viewport.Show");
    }
    if (SUI::BeginPopupMenu("Viewport.Show"))
    {
        DrawMenu(FViewport::BuildShowMenu(Data, Editor));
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
        DrawMenu(FViewport::BuildLayoutMenu(Data));
        SUI::EndPopupMenu();
    }
}

void SViewportPanel::DrawPlayOverlay(const SUICanvas& Canvas, FVector2 Size)
{
    // An amber frame, a banner and the stats
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FPlayOverlayView Play = FViewport::GetPlayOverlay(Data, Editor);
    Canvas.StrokeRect({1.0f, 1.0f}, Size - FVector2{1.0f, 1.0f}, Colors.Warning, SUI::Scaled(2.0f));
    const SUIFontScope Font(EUIFont::Small);
    const float Width = SUI::MeasureText(Play.Banner, EUIFont::Small) + SUI::Scaled(30.0f);
    const float Height = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(6.0f);
    const FVector2 Min{(Size.X - Width) * 0.5f, SUI::Scaled(8.0f)};
    Canvas.FillRect(Min, Min + FVector2{Width, Height}, FColor{40, 30, 12, 235}, Height * 0.5f);
    Canvas.StrokeRect(Min, Min + FVector2{Width, Height}, FColor::FromHex(0x6B5326), 1.0f, Height * 0.5f);
    Canvas.FillCircle(Min + FVector2{SUI::Scaled(12.0f), Height * 0.5f}, SUI::Scaled(3.0f), Colors.Warning);
    Canvas.Text(Min + FVector2{SUI::Scaled(20.0f), SUI::Scaled(3.0f)}, Play.Banner, FColor::FromHex(0xF2CC8F));
    const SUIFontScope Mono(EUIFont::MonoSmall);
    const float StatsWidth = SUI::MeasureText("entities  00000", EUIFont::MonoSmall) + SUI::Scaled(16.0f);
    const float StatsHeight = SUI::GetLineHeight(EUIFont::MonoSmall) * static_cast<float>(Play.Stats.Num()) + SUI::Scaled(12.0f);
    const FVector2 StatsMin{Size.X - StatsWidth - SUI::Scaled(8.0f), SUI::Scaled(8.0f)};
    Canvas.FillRect(StatsMin, StatsMin + FVector2{StatsWidth, StatsHeight}, Colors.Chrome.WithAlpha(230), SUI::Scaled(3.0f));
    Canvas.StrokeRect(StatsMin, StatsMin + FVector2{StatsWidth, StatsHeight}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    float Line = StatsMin.Y + SUI::Scaled(6.0f);
    for (const FString& Text : Play.Stats)
    {
        Canvas.Text({StatsMin.X + SUI::Scaled(8.0f), Line}, Text, Colors.TextMuted);
        Line += SUI::GetLineHeight(EUIFont::MonoSmall);
    }
}

void SViewportPanel::DrawOverlays(const SUICanvas& Canvas)
{
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FViewportOverlayView Overlay = FViewport::GetOverlay(Data, Editor, Colors.Accent, Colors.TextFaint);

    // Lines: colliders, camera frames (dashed) and the selection's bounds; then the frames' names
    for (const FOverlayLine& Line : Overlay.Lines)
    {
        if (Line.bDashed)
        {
            Canvas.DashedLine(Line.From, Line.To, Line.Color, SUI::Scaled(6.0f), SUI::Scaled(4.0f));
        }
        else
        {
            Canvas.Line(Line.From, Line.To, Line.Color, Line.Width);
        }
    }
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        for (const FOverlayText& Text : Overlay.Texts)
        {
            Canvas.Text(Text.Position + FVector2{SUI::Scaled(4.0f), SUI::Scaled(3.0f)}, Text.Text, Text.Color);
        }
    }

    // A marker on every entity, the selected ones larger: a light, or a camera in perspective, shows as a badge, and a camera in the orthographic views as a camera
    for (const FOverlayMarker& Marker : Overlay.Markers)
    {
        if (Marker.Icon == EMarkerIcon::Badge)
        {
            DrawBadge(Canvas, Marker);
        }
        else if (Marker.Icon == EMarkerIcon::Camera)
        {
            const FVector2 Half{SUI::Scaled(8.0f), SUI::Scaled(5.5f)};
            const FVector2 Offset{SUI::Scaled(2.0f), 0.0f};
            const FVector2 Back{SUI::Scaled(5.0f), 0.0f};
            Canvas.FillRect(Marker.Position - Half - Offset, Marker.Position + Half - Back, FColor{17, 19, 23, 220}, SUI::Scaled(2.0f));
            Canvas.StrokeRect(Marker.Position - Half - Offset, Marker.Position + Half - Back, Marker.Color, 1.5f, SUI::Scaled(2.0f));
            Canvas.Line(Marker.Position + FVector2{SUI::Scaled(4.0f), 0.0f}, Marker.Position + FVector2{SUI::Scaled(9.0f), -SUI::Scaled(4.0f)}, Marker.Color, 1.5f);
            Canvas.Line(Marker.Position + FVector2{SUI::Scaled(4.0f), 0.0f}, Marker.Position + FVector2{SUI::Scaled(9.0f), SUI::Scaled(4.0f)}, Marker.Color, 1.5f);
        }
        else
        {
            Canvas.StrokeCircle(Marker.Position, SUI::Scaled(Marker.bSelected ? 7.0f : 4.0f), Marker.Color, Marker.bSelected ? 2.0f : 1.0f);
        }
    }

    // The gizmo of the tool on the selection: arrows, rings or boxes, with squares between the axes
    if (Overlay.Gizmo.bVisible)
    {
        for (const FGizmoShape& Shape : Overlay.Gizmo.Shapes)
        {
            if (Shape.bFilled)
            {
                Canvas.FillConvex(Shape.Points, Shape.Color);
            }
            else
            {
                Canvas.Polyline(Shape.Points, Shape.Color, Shape.Width, Shape.bClosed);
            }
        }
    }
}

void SViewportPanel::DrawBadge(const SUICanvas& Canvas, const FOverlayMarker& Marker)
{
    // A dark disc in a ring, the accent when selected
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Center = Marker.Position;
    const float Radius = SUI::Scaled(12.0f);
    const FColor Picture = FColor::FromHex(0xC5CAD3);
    Canvas.FillCircle(Center, Radius, Colors.Chrome.WithAlpha(191));
    Canvas.StrokeCircle(Center, Radius, Marker.bSelected ? Colors.Accent : FColor::FromHex(0x3A404C), Marker.bSelected ? 2.0f : 1.0f);
    switch (Marker.Picture)
    {
    case EBadgePicture::Sun:
    {
        // A disc with eight rays
        const FColor Sun = FColor::FromHex(0xF2CC8F);
        Canvas.FillCircle(Center, SUI::Scaled(3.5f), Sun);
        for (int32 Ray = 0; Ray < 8; ++Ray)
        {
            const FVector2 Direction = FVector2::FromAngle(FMath::Pi * 0.25f * static_cast<float>(Ray));
            Canvas.Line(Center + Direction * SUI::Scaled(5.5f), Center + Direction * SUI::Scaled(7.5f), Sun, 1.5f);
        }
        break;
    }
    case EBadgePicture::Sky:
    {
        // A cloud: three round tops on a flat base
        Canvas.FillCircle(Center + FVector2{-SUI::Scaled(3.5f), SUI::Scaled(1.0f)}, SUI::Scaled(3.0f), Picture);
        Canvas.FillCircle(Center + FVector2{SUI::Scaled(0.5f), -SUI::Scaled(1.0f)}, SUI::Scaled(4.0f), Picture);
        Canvas.FillCircle(Center + FVector2{SUI::Scaled(4.0f), SUI::Scaled(1.5f)}, SUI::Scaled(2.5f), Picture);
        Canvas.FillRect(Center + FVector2{-SUI::Scaled(3.5f), SUI::Scaled(1.0f)}, Center + FVector2{SUI::Scaled(4.0f), SUI::Scaled(4.0f)}, Picture);
        break;
    }
    case EBadgePicture::Point:
    {
        // A bulb on a small base
        const FColor Bulb = FColor::FromHex(0xF2CC8F);
        Canvas.FillCircle(Center + FVector2{0.0f, -SUI::Scaled(1.5f)}, SUI::Scaled(4.5f), Bulb);
        Canvas.FillRect(Center + FVector2{-SUI::Scaled(2.0f), SUI::Scaled(3.5f)}, Center + FVector2{SUI::Scaled(2.0f), SUI::Scaled(6.0f)}, Picture);
        break;
    }
    case EBadgePicture::Spot:
    {
        // A lamp head with its beam widening below
        const FColor Beam = FColor::FromHex(0xF2CC8F);
        Canvas.FillRect(Center + FVector2{-SUI::Scaled(2.5f), -SUI::Scaled(6.5f)}, Center + FVector2{SUI::Scaled(2.5f), -SUI::Scaled(3.0f)}, Picture);
        const FVector2 Cone[] = {Center + FVector2{-SUI::Scaled(2.5f), -SUI::Scaled(3.0f)}, Center + FVector2{SUI::Scaled(2.5f), -SUI::Scaled(3.0f)}, Center + FVector2{SUI::Scaled(6.0f), SUI::Scaled(6.0f)}, Center + FVector2{-SUI::Scaled(6.0f), SUI::Scaled(6.0f)}};
        Canvas.FillConvex(Cone, Beam);
        break;
    }
    case EBadgePicture::Camera:
    {
        // A body with a lens in front
        const FVector2 BodyMin = Center + FVector2{-SUI::Scaled(6.0f), -SUI::Scaled(3.5f)};
        const FVector2 BodyMax = Center + FVector2{SUI::Scaled(2.0f), SUI::Scaled(3.5f)};
        Canvas.StrokeRect(BodyMin, BodyMax, Picture, 1.5f, SUI::Scaled(1.5f));
        const FVector2 Lens[] = {Center + FVector2{SUI::Scaled(2.0f), 0.0f}, Center + FVector2{SUI::Scaled(6.5f), -SUI::Scaled(3.0f)}, Center + FVector2{SUI::Scaled(6.5f), SUI::Scaled(3.0f)}};
        Canvas.FillConvex(Lens, Picture);
        break;
    }
    }
}

bool SViewportPanel::DrawNavigation(const SUICanvas& Canvas, FVector2 Size)
{
    // A disc with the three axes as the view sees them; a click on a ball looks along that axis
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Radius = SUI::Scaled(NavigationRadius);
    const FVector2 Center{SUI::Scaled(NavigationMargin) + Radius, Size.Y - SUI::Scaled(NavigationMargin) - Radius};
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float Reach = SUI::Scaled(32.0f);
    Canvas.FillCircle(Center, Radius, Colors.Chrome.WithAlpha(140));
    const TArray<FNavigationBall> Balls = FViewportNavigation::GetNavigation(Data);
    for (const FNavigationBall& Ball : Balls)
    {
        if (Ball.bPositive)
        {
            Canvas.Line(Center, Center + Ball.Offset * Reach, FViewportGizmo::GetAxisColor(Ball.Color), 2.0f);
        }
    }
    for (const FNavigationBall& Ball : Balls)
    {
        const FVector2 Position = Center + Ball.Offset * Reach;
        const float BallRadius = SUI::Scaled(Ball.bPositive ? 8.0f : 6.0f);
        const bool bHovered = (Mouse - Position).Length() <= BallRadius;
        const FColor Color = FViewportGizmo::GetAxisColor(Ball.Color);
        if (Ball.bPositive)
        {
            Canvas.FillCircle(Position, BallRadius, Color.WithAlpha(bHovered ? 255 : 230));
            const SUIFontScope Font(EUIFont::Small);
            Canvas.Text(Position - FVector2{SUI::MeasureText(Ball.Label, EUIFont::Small) * 0.5f, SUI::GetLineHeight(EUIFont::Small) * 0.5f}, Ball.Label, FColor{17, 19, 23, 255});
        }
        else
        {
            Canvas.FillCircle(Position, BallRadius, FColor{17, 19, 23, 230});
            Canvas.StrokeCircle(Position, BallRadius, Color, bHovered ? 2.0f : 1.5f);
        }
        if (bHovered && Canvas.WasClicked())
        {
            Data.View.SwitchView(Ball.View, Data.PictureSize);
        }
    }

    // Beside it, level with its middle: the view's name, which opens the view menu, then how to move on the same line
    const FString Label = FViewportNavigation::GetViewLabel(Data);
    const SUIFontScope Font(EUIFont::Text);
    const float LabelWidth = SUI::MeasureText(Label) + SUI::Scaled(16.0f);
    const float LabelHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::Scaled(6.0f);
    const FVector2 LabelMin{Center.X + Radius + SUI::Scaled(8.0f), FMath::Round(Center.Y - LabelHeight * 0.5f)};
    const bool bLabelHovered = Mouse.X >= LabelMin.X && Mouse.X <= LabelMin.X + LabelWidth && Mouse.Y >= LabelMin.Y && Mouse.Y <= LabelMin.Y + LabelHeight;
    Canvas.FillRect(LabelMin, LabelMin + FVector2{LabelWidth, LabelHeight}, bLabelHovered ? Colors.Hover : Colors.Chrome.WithAlpha(205), SUI::Scaled(3.0f));
    Canvas.StrokeRect(LabelMin, LabelMin + FVector2{LabelWidth, LabelHeight}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    Canvas.Text(LabelMin + FVector2{SUI::Scaled(8.0f), SUI::Scaled(3.0f)}, Label, Colors.Text);
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        const FString Hint = FViewportNavigation::GetMoveHint(Data);
        const FVector2 HintMin{LabelMin.X + LabelWidth + SUI::Scaled(6.0f), LabelMin.Y + SUI::Scaled(2.0f)};
        const FVector2 HintMax{HintMin.X + SUI::MeasureText(Hint) + SUI::Scaled(12.0f), LabelMin.Y + LabelHeight - SUI::Scaled(2.0f)};
        Canvas.FillRect(HintMin, HintMax, Colors.Chrome.WithAlpha(170), SUI::Scaled(3.0f));
        Canvas.Text({HintMin.X + SUI::Scaled(6.0f), FMath::Round(LabelMin.Y + (LabelHeight - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f)}, Hint, Colors.TextFaint);
    }
    // Each pane has its own view menu, which changes that pane's camera
    const FString MenuId = FString::Format("Viewport.Views{}", Data.CurrentPane);
    if (bLabelHovered && Canvas.WasClicked())
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (SUI::BeginPopupMenu(MenuId))
    {
        DrawMenu(FViewport::BuildViewMenu(Data));
        SUI::EndPopupMenu();
    }
    return (Mouse - Center).Length() <= Radius || bLabelHovered;
}

void SViewportPanel::Render(MRenderer& Renderer)
{
    // Each pane drawn this frame, into its own picture
    for (const int32 Index : DrawnPanes)
    {
        while (Pictures.Num() <= Index)
        {
            Pictures.Add(TUniquePtr<MTexture>());
            FrozenCulling.Add({});
        }
        FViewport::SelectPane(Data, Index);
        RenderPane(Renderer, Pictures[Index], FrozenCulling[Index]);
    }
    DrawnPanes.SetNum(0);
    FViewport::SelectPane(Data, Data.ActivePane);
}

void SViewportPanel::RenderPane(MRenderer& Renderer, TUniquePtr<MTexture>& Picture, TOptional<FFrozenCulling>& Frozen)
{
    const FVector2 PictureSize{FMath::Floor(Data.PictureSize.X), FMath::Floor(Data.PictureSize.Y)};
    if (PictureSize.X < 1.0f || PictureSize.Y < 1.0f)
    {
        return;
    }

    // The picture follows the panel's size
    if (!Picture.IsValid() || Picture->GetSize().X != PictureSize.X || Picture->GetSize().Y != PictureSize.Y)
    {
        TResult<TUniquePtr<MTexture>> Created = Renderer.CreateRenderTarget(PictureSize);
        if (Created.IsError())
        {
            return;
        }
        Picture = Created.StealValue();
    }
    MApplication& Application = Editor.GetApplication();
    MWorld& World = Editor.GetShownWorld();
    Renderer.SetRenderTarget(Picture.Get());
    if (MGame* const Game = Editor.GetGame(); Game != nullptr && !Editor.IsEjected())
    {
        // The game as it draws itself: its camera, its backdrop, the sprites and its overlay. While paused, edits in Details show at once
        if (Editor.IsPaused())
        {
            World.RefreshTransforms();
        }
        const float Alpha = Editor.IsPaused() ? 1.0f : Application.GetFixedStepAlpha();
        const MDebugDraw* const Debug = Application.GetSession().GetSubsystem<MDebugDraw>();
        FRenderFrame Frame = FRenderFrames::Build(World, Alpha, Debug);
        FRenderViews::FreezeCulling(Debug, World, PictureSize, Frame.Scene, Frozen);
        Renderer.Clear(FRenderViews::GetBackground(Frame.Scene.ViewMode, Renderer.GetClearColor()));
        Renderer.SetCamera(FCameraView());
        Data.DrawnSprites = Frame.Sprites.Num();
        WorldRenderer->ApplyCamera(Frame, Renderer);
        WorldRenderer->DrawMeshes(World, Frame, Renderer);
        FRenderViews::DrawFrozenCulling(Frozen, World, Renderer);
        if (Data.ProbePixel.IsSet())
        {
            Renderer.RequestLightProbe(Data.ProbePixel.GetValue());
        }
        Renderer.SetViewMode(Frame.Scene.ViewMode);
        Game->OnRenderBackground(Renderer);
        WorldRenderer->DrawSprites(Frame, Renderer);
        Game->OnRender(Renderer);
        Renderer.SetViewMode(ESceneViewMode::Lit);
        WorldRenderer->DrawDebug(Frame, Renderer);
        Data.PlayView = FRenderFrames::GetCameraView(Frame, PictureSize / Data.Density);
        Data.bPlayCameraShown = true;
        FVector2 Place;
        float Radius = 0.0f;
        if (FViewport::GetPlaySelection(Data, Editor, Place, Radius))
        {
            Renderer.DrawWorldCircle(Place, Radius, SUI::GetStyle().Colors.Accent);
        }
        Renderer.SetRenderTarget(nullptr);
        return;
    }

    // The edit world as the view sees it: the grid, then the sprites in the view mode
    World.RefreshTransforms();
    const ESceneViewMode Mode = FRenderViews::FindMode(FViewport::GetMode(Editor));
    Renderer.Clear(FRenderViews::GetBackground(Mode, FViewport::GetBackground(Editor, SUI::GetStyle().Colors.Base)));
    Renderer.SetCamera(FCameraView());
    if (Data.bShowGrid)
    {
        for (const FGridLine& Line : FViewport::GetGridLines(Data, SUI::GetStyle().Colors.LineSoft))
        {
            if (Line.From.X == Line.To.X || Line.From.Y == Line.To.Y)
            {
                Renderer.FillRect(Line.From, {FMath::Max(Line.To.X - Line.From.X, 1.0f), FMath::Max(Line.To.Y - Line.From.Y, 1.0f)}, Line.Color);
            }
            else
            {
                Renderer.DrawLine(Line.From, Line.To, Line.Color);
            }
        }
    }
    RenderMeshes(Renderer, *Picture, Mode, Frozen);
    TArray<FSpriteQuad> Quads = Data.bShowSprites ? FViewport::GatherSprites(Data, Editor, [this](FAssetId Id) { return WorldRenderer->FindTexture(Id); }) : TArray<FSpriteQuad>();

    // What a dragged asset would place, faded, over the world
    Quads.Append(FViewport::GatherDropPreview(Data, Editor, [this](FAssetId Id) { return WorldRenderer->FindTexture(Id); }));
    static constexpr int32 Indices[] = {0, 1, 2, 0, 2, 3};
    const bool bWireframe = Mode == ESceneViewMode::Wireframe;
    Renderer.SetViewMode(Mode);
    for (int32 Index = 0; Index < Quads.Num(); ++Index)
    {
        const FSpriteQuad& Quad = Quads[Index];
        if (Quad.bBehind)
        {
            continue;
        }
        if (bWireframe)
        {
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Renderer.DrawLine(Quad.Corners[Corner], Quad.Corners[(Corner + 1) % 4], Quad.Tint.WithAlpha(255), 1.0f);
            }
            continue;
        }
        const FVector2 Coordinates[] = {Quad.TexelMin, {Quad.TexelMax.X, Quad.TexelMin.Y}, Quad.TexelMax, {Quad.TexelMin.X, Quad.TexelMax.Y}};
        FRenderVertex Vertices[4];
        for (int32 Corner = 0; Corner < 4; ++Corner)
        {
            Vertices[Corner] = {Quad.Corners[Corner], Quad.Tint, Coordinates[Corner]};
        }
        Renderer.DrawTriangles(Quad.Texture, Vertices, Indices);
    }
    Renderer.SetViewMode(ESceneViewMode::Lit);
    Renderer.SetRenderTarget(nullptr);
}

void SViewportPanel::RenderMeshes(MRenderer& Renderer, MTexture& Picture, ESceneViewMode Mode, TOptional<FFrozenCulling>& Frozen)
{
    // The shown world's meshes, kept from frame to frame, and the drop preview's on the pane it is over, drawn for this frame only
    MWorld& World = Editor.GetShownWorld();
    TArray<FRenderMesh> Preview;
    if (Data.DropPreview.IsValid() && Data.DropPreviewPane == Data.CurrentPane)
    {
        Data.DropPreview->RefreshTransforms();
        Preview = FViewportScene::GatherMeshes(*Data.DropPreview);
    }

    // A new pass, so the scene draws over the grid; the sprites then draw over the scene. Frozen
    // culling follows its switch even with nothing to draw
    const MDebugDraw* const Debug = Editor.GetApplication().GetSession().GetSubsystem<MDebugDraw>();
    FRenderFrame Frame = FViewportScene::MakeFrame(World, Data.View, Data.PictureSize, Mode);
    FRenderViews::FreezeCulling(Debug, World, Data.PictureSize, Frame.Scene, Frozen);
    if (Preview.IsEmpty() && !FViewportScene::HasMeshes(World))
    {
        return;
    }
    Renderer.SetRenderTarget(&Picture);
    Frame.bScene = true;
    // Lights of entities hidden in the editor give no light, as their meshes draw nothing
    FRenderFrames::AddLocalLights(World, 1.0f, Frame.Lights, [this](MEntity Entity) { return Editor.IsPlaying() || !Editor.IsHiddenInEditor(Entity); });
    Frame.bLightRanges = Debug != nullptr && Debug->IsShown(FRenderViews::RangesCategory);
    Frame.bCascadeVolumes = Debug != nullptr && Debug->IsShown(FRenderViews::VolumesCategory);
    const uint64 Rules = static_cast<uint64>(Editor.GetHiddenChanges()) * 2 + (Editor.IsPlaying() ? 1 : 0);
    if (Rules != EditRules)
    {
        EditRules = Rules;
        EditRenderer->ResetMeshes();
    }
    EditRenderer->DrawMeshes(World, Frame, Renderer);

    // Each preview mesh loads on a worker the first time it is seen, and its lamps light the scene too
    MAssetManager& Assets = Editor.GetApplication().GetAssets();
    for (const FRenderMesh& Mesh : Preview)
    {
        const TSharedPtr<MStaticMesh> Found = Assets.FindMesh(Mesh.Mesh);
        if (!Found.IsValid())
        {
            Assets.RequestMesh(Mesh.Mesh);
            continue;
        }
        Renderer.DrawMesh(*Found, Mesh.Transform, Mesh.Tint, Mesh.bCastShadows, Mesh.EmissiveScale, Mesh.Cell, Mesh.bMoved, Mesh.Id);
        TArray<FRenderLight> Lamps;
        FRenderFrames::AddMeshLights(Found->GetLights(), Mesh, Lamps);
        for (const FRenderLight& Lamp : Lamps)
        {
            if (Frame.bLocalLights)
            {
                Renderer.DrawLight(Lamp);
            }
        }
    }
    FRenderViews::DrawFrozenCulling(Frozen, World, Renderer);
}
