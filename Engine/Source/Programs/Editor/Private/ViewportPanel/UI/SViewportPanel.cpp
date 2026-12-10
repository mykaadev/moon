#include "ViewportPanel/UI/SViewportPanel.h"

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/UI/SMenuList.h"
#include "Debug/MDebugDraw.h"
#include "MEditor.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderer.h"
#include "Rendering/MTexture.h"
#include "Rendering/MWorldRenderer.h"
#include "Rendering/UI/STextureOverlay.h"
#include "Rendering/UI/SViewOverlay.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportDrawing.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportNavigation.h"

// The navigation disc in the bottom-left corner: its radius, and its distance from the edges, in unscaled pixels
static constexpr float NavigationRadius = 45.0f;
static constexpr float NavigationMargin = 6.0f;

SViewportPanel::SViewportPanel(MEditor& InEditor)
    : SEditorPanel(InEditor)
{
}

SViewportPanel::~SViewportPanel() = default;

void SViewportPanel::OnStart()
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetRenderAssets(), Application.GetRenderer());
    FViewport::Start(Data, Editor);
}

void SViewportPanel::OnStop()
{
    FViewport::Stop(Editor);
    PaneRenders.Clear();
    for (TUniquePtr<MTexture>& Texture : BadgeTextures)
    {
        Texture.Reset();
    }
    BadgeTextureSize = 0;
    WorldRenderer.Reset();
}

TArray<FUIPanelDesc> SViewportPanel::MakeTabs()
{
    return {FUIPanelDesc{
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
    }};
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
    Data.GetPane().View.SwitchView(View, Data.GetPane().PictureSize);
}

void SViewportPanel::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return FViewportMenus::RunMenuItem(Data, Editor, Item);
    };
    SMenuList::DrawAndRun(Items, Run);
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
    const FVector2 PaneSize{
        FMath::Floor((Room.X - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns)),
        FMath::Floor((Room.Y - Gap * static_cast<float>(Rows - 1)) / static_cast<float>(Rows))};
    DrawnPanes.SetNum(0);
    bool bOpenMenu = false;

    // The marks are the same in every pane, so they are made once a frame
    const FUIColors& Colors = SUI::GetStyle().Colors;
    PaneRenders.SetNum(Data.Panes.Num());
    Marks = Editor.IsViewingGame() ? FViewportOverlayView{} : FViewportDrawing::GetMarks(Data, Editor, Colors.Accent, Colors.TextFaint);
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
        DrawMenu(FViewportMenus::BuildContextMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
}

MTexture* SViewportPanel::GetPicture(int32 Index) const
{
    return PaneRenders.IsValidIndex(Index) ? PaneRenders[Index].Picture.Get() : nullptr;
}

bool SViewportPanel::DrawPane(int32 Index, FVector2 Size, bool bSplit)
{
    // The picture, then what lies over it: the editor's overlay, or the game's own UI through its camera
    FViewport::SelectPane(Data, Index);
    const SUICanvas Canvas(FString::Format("Picture{}", Index), Size);
    FViewport::BeginFrame(Data, Editor, Size, SUI::GetPixelDensity());
    if (const MTexture* const Picture = GetPicture(Index))
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }
    const bool bViewingGame = Editor.IsViewingGame();
    if (bViewingGame)
    {
        DrawGameUI(Canvas, Index);
    }
    else
    {
        DrawOverlays(Canvas, Size);
    }

    // The textures view: every texture on the GPU, over either picture
    if (const MDebugDraw* const Debug = Editor.GetDebugDraw())
    {
        STextureOverlay::DrawIfShown(Canvas, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Debug,
            Editor.GetApplication().GetRenderer());
    }
    if (Editor.IsPlaying())
    {
        DrawPlayOverlay(Canvas, Size);
    }
    DrawDrop(Canvas, Index, Size);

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
    return Index == Data.ActivePane && HandlePaneInput(Canvas, bOverNavigation);
}

bool SViewportPanel::HandlePaneInput(const SUICanvas& Canvas, bool bOverNavigation)
{
    const bool bViewingGame = Editor.IsViewingGame();
    const FViewportInput Input = FViewportNavigation::ReadInput(Canvas, Editor);
    const bool bDragging = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle;

    // While a button holds the picture, or the mouse is held, its keys fly, play or do nothing rather than run commands
    if ((bDragging && !bViewingGame) || Editor.GetApplication().GetInput().IsMouseCaptured())
    {
        Editor.HoldShortcuts();
    }
    const bool bOpenMenu = FViewport::HandleInput(Data, Editor, Input, bOverNavigation);
    FViewport::UpdateHover(Data, Editor, Input, Canvas.IsHovered() && !bOverNavigation && !bViewingGame);

    // Flying, orbiting and panning in perspective hold the mouse, so it never stops at the screen's edge
    if (!bViewingGame)
    {
        FViewportNavigation::HoldMouse(Data, Editor, Input);
    }
    FViewportEdits::UpdatePilot(Data, Editor, bDragging || Input.Wheel != 0.0f);
    return bOpenMenu;
}

void SViewportPanel::DrawGameUI(const SUICanvas& Canvas, int32 Index)
{
    // The game's own picture has no overlay; its debug words and UI go over it
    PaneRenders[Data.CurrentPane].Overlay = {};
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    const FUIFont Font = Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall);
    const bool bTools = Debug != nullptr && Data.bPlayCameraShown;
    if (bTools)
    {
        FDebugShapes::DrawTexts(Debug->GetShapes(), Data.PlayView, Canvas, Font);
    }
    Editor.GetGame()->OnDrawUI(Canvas, Data.PlayView);
    if (!bTools)
    {
        return;
    }

    // The view tools over the game's own UI, so its hints never hide them; the next picture reads the probe's pixel
    if (const MTexture* const Picture = GetPicture(Index))
    {
        MRenderer& Renderer = Editor.GetApplication().GetRenderer();
        FViewport::SetProbePixel(Data,
            SViewOverlay::Draw(Canvas, Font, *Debug, Renderer, FVector2::One() * SUI::GetPixelDensity(), Picture));
    }
}

void SViewportPanel::DrawDrop(const SUICanvas& Canvas, int32 Index, FVector2 Size)
{
    // An asset dragged from the Content Browser: each pane that can place it is outlined, and the one under the mouse
    // says what letting go does
    const TOptional<FString> Dragged = SUI::GetDragged(FAssetPlacement::DragType);
    if (!Dragged.IsSet())
    {
        if (Data.DropPreview.IsValid())
        {
            FViewport::EndDropPreview(Data);
        }
        return;
    }
    const FString Action = FViewport::DescribeDrop(Editor, Dragged.GetValue());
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
        Canvas.StrokeRect({1.0f, 1.0f}, Size - FVector2{1.0f, 1.0f},
            Drop.bOver ? Colors.Accent : Colors.Accent.WithAlpha(110), Drop.bOver ? 2.0f : 1.0f);
        if (Drop.bOver)
        {
            DrawDropPill(Canvas, Size, Action);
        }
    }
    if (Drop.bDropped)
    {
        FViewport::EndDropPreview(Data);
        FViewport::ActivatePane(Data, Index);
        FViewport::Drop(Data, Editor, Drop.Payload, Canvas.GetMousePosition());
    }
}

void SViewportPanel::DrawDropPill(const SUICanvas& Canvas, FVector2 Size, FStringView Action)
{
    // The pane tinted, with a pill at its top
    const FUIColors& Colors = SUI::GetStyle().Colors;
    Canvas.FillRect({0.0f, 0.0f}, Size, Colors.Accent.WithAlpha(18));
    const float Padding = SUI::Scaled(10.0f);
    const float PillWidth = SUI::MeasureText(Action, EUIFont::Text) + Padding * 2.0f;
    const float PillHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::Scaled(8.0f);
    const FVector2 PillMin{(Size.X - PillWidth) * 0.5f, SUI::Scaled(12.0f)};
    Canvas.FillRect(PillMin, PillMin + FVector2{PillWidth, PillHeight}, Colors.Accent, PillHeight * 0.5f);
    Canvas.Text({PillMin.X + Padding, PillMin.Y + SUI::Scaled(4.0f)}, Action, Colors.Base);
}

void SViewportPanel::DrawPlayOverlay(const SUICanvas& Canvas, FVector2 Size)
{
    // An amber frame, a banner and the stats
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FPlayOverlayView Play = FViewportDrawing::GetPlayOverlay(Data, Editor);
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

void SViewportPanel::DrawOverlays(const SUICanvas& Canvas, FVector2 Size)
{
    // Made once for the pane: the renderer draws its lines and markers into the scene, the canvas its words and the gizmo
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FViewportOverlayView& Overlay = PaneRenders[Data.CurrentPane].Overlay;
    Overlay = FViewportDrawing::GetOverlay(Data, Editor, Colors.Accent, Colors.TextFaint, Colors.LineSoft, Colors.TextMuted);
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        for (const FOverlayText& Text : Overlay.Texts)
        {
            Canvas.Text(Text.Position + FVector2{SUI::Scaled(4.0f), SUI::Scaled(3.0f)}, Text.Text, Text.Color);
        }
    }

    // The gizmo of the tool on the selection: arrows, rings or boxes, with squares between the axes
    for (const FGizmoShape& Shape : Overlay.GizmoShapes)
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

    // The view mode's legend, above the navigation disc
    const MDebugDraw* const Debug = Editor.GetDebugDraw();
    if (const FDebugCategory* const Mode = Debug != nullptr ? Debug->FindCategory(Debug->GetMode()) : nullptr)
    {
        const float Footer = SUI::Scaled(NavigationMargin * 2.0f + NavigationRadius * 2.0f);
        SUICanvas Legend(Canvas.GetOrigin(), {Size.X, FMath::Max(Size.Y - Footer, 0.0f)}, EUICanvasLayer::CurrentPanel);
        SViewOverlay::DrawLegend(Legend, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Mode);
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
            Canvas.Text(Position
                    - FVector2{SUI::MeasureText(Ball.Label, EUIFont::Small) * 0.5f,
                        SUI::GetLineHeight(EUIFont::Small) * 0.5f},
                Ball.Label, FColor{17, 19, 23, 255});
        }
        else
        {
            Canvas.FillCircle(Position, BallRadius, FColor{17, 19, 23, 230});
            Canvas.StrokeCircle(Position, BallRadius, Color, bHovered ? 2.0f : 1.5f);
        }
        if (bHovered && Canvas.WasClicked())
        {
            Data.GetPane().View.SwitchView(Ball.View, Data.GetPane().PictureSize);
        }
    }
    // While flying, the speed shows above the disc, so a turn of the wheel can be seen
    if (Data.bFlying)
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        const FString Speed = FViewportNavigation::GetFlySpeedLabel(Data);
        const FVector2 SpeedMin{Center.X - Radius, Center.Y - Radius - SUI::GetLineHeight(EUIFont::MonoSmall) - SUI::Scaled(10.0f)};
        const FVector2 SpeedMax{SpeedMin.X + SUI::MeasureText(Speed) + SUI::Scaled(12.0f),
            SpeedMin.Y + SUI::GetLineHeight(EUIFont::MonoSmall) + SUI::Scaled(4.0f)};
        Canvas.FillRect(SpeedMin, SpeedMax, Colors.Chrome.WithAlpha(190), SUI::Scaled(3.0f));
        Canvas.Text(SpeedMin + FVector2{SUI::Scaled(6.0f), SUI::Scaled(2.0f)}, Speed, Colors.TextMuted);
    }

    // Split panes name their view beside the disc; one pane has only the bar's view control
    const bool bOverLabel = FViewport::GetPaneCount(Data) > 1
        && DrawViewLabel(Canvas, {Center.X + Radius + SUI::Scaled(8.0f), Center.Y});
    return (Mouse - Center).Length() <= Radius || bOverLabel;
}

bool SViewportPanel::DrawViewLabel(const SUICanvas& Canvas, FVector2 LeftMiddle)
{
    // The view's name, which opens this pane's view menu
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FString Label = FViewportNavigation::GetViewLabel(Data);
    const SUIFontScope Font(EUIFont::Text);
    const float LabelWidth = SUI::MeasureText(Label) + SUI::Scaled(16.0f);
    const float LabelHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::Scaled(6.0f);
    const FVector2 LabelMin{LeftMiddle.X, FMath::Round(LeftMiddle.Y - LabelHeight * 0.5f)};
    const bool bHovered = Mouse.X >= LabelMin.X && Mouse.X <= LabelMin.X + LabelWidth && Mouse.Y >= LabelMin.Y
        && Mouse.Y <= LabelMin.Y + LabelHeight;
    Canvas.FillRect(LabelMin, LabelMin + FVector2{LabelWidth, LabelHeight},
        bHovered ? Colors.Hover : Colors.Chrome.WithAlpha(205), SUI::Scaled(3.0f));
    Canvas.StrokeRect(LabelMin, LabelMin + FVector2{LabelWidth, LabelHeight}, Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    Canvas.Text(LabelMin + FVector2{SUI::Scaled(8.0f), SUI::Scaled(3.0f)}, Label, Colors.Text);
    const FString MenuId = FString::Format("Viewport.Views{}", Data.CurrentPane);
    if (bHovered && Canvas.WasClicked())
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (SUI::BeginPopupMenu(MenuId))
    {
        DrawMenu(FViewportMenus::BuildViewMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    return bHovered;
}
