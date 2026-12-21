#include "ViewportPanel/UI/SViewportPanel.h"

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "Assets/MAssetLoader.h"
#include "Debug/MDebugDraw.h"
#include "Input/MInput.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "Menus/UI/SMenuList.h"
#include "Panels/FEditorPanels.h"
#include "Rendering/Library/FDebugShapes.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/MRenderAssets.h"
#include "Rendering/MRenderViews.h"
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

// The navigation disc in the bottom-left corner: its radius, ball reach and edge distance
static constexpr float NavigationRadius = 40.0f;
static constexpr float NavigationReach = 28.0f;
static constexpr float NavigationMargin = 6.0f;

SViewportPanel::SViewportPanel(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor)
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetSubsystem<MRenderAssets>(), Application.GetSubsystem<MAssetLoader>(), Application.GetSubsystem<MRenderer>());
    FViewport::Start(*this, Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::Viewport, "Viewport");
    Panel.OldIds = {"Level.Viewport"};
    Panel.Group = FUIPanelGroups::Scene;
    Panel.bMainSection = true;
    Panel.bListed = false;
    Panel.Icon = EUIIcon::Map;
    Panel.DefaultDock = EUIDock::Center;
    Panel.bOpenByDefault = true;
    Panel.bCanClose = false;
    Panel.bPassesKeys = true;
    Panel.bShowsScene = true;
    Panel.Draw = [this]()
    {
        Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

SViewportPanel::~SViewportPanel()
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

FVector SViewportPanel::GetViewCenter() const
{
    return FViewport::GetViewCenter(Data);
}

void SViewportPanel::SetTool(EViewportTool Tool)
{
    FViewport::SetTool(Data, Tool);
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

    // The panes in a row or a grid; the game takes the whole panel in the active pane
    const int32 Count = Editor.IsViewingGame() ? 1 : FViewport::GetPaneCount(Data);
    const FVector2 Room = SUI::GetAvailableSize();
    const float Gap = SUI::Scaled(2.0f);
    const int32 Columns = Count >= 2 ? 2 : 1;
    const int32 Rows = Count >= 4 ? 2 : 1;
    const FVector2 PaneSize = FVector2(FMath::Floor((Room.X - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns)),
        FMath::Floor((Room.Y - Gap * static_cast<float>(Rows - 1)) / static_cast<float>(Rows)));
    DrawnPanes.SetNum(0);
    bool bOpenMenu = false;

    // The marks are the same in every pane, so they are made once a frame
    const FUIColors& Colors = SUI::GetStyle().Colors;
    PaneRenders.SetNum(Data.Panes.Num());
    Marks = Editor.IsViewingGame() ? FViewportOverlayView() : FViewportDrawing::GetMarks(Data, Editor, Colors.Accent, Colors.TextFaint);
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
    // The picture, then what lies over it: the editor's overlay or the game's own UI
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
            Editor.GetApplication().GetSubsystem<MRenderer>());
    }
    if (Editor.IsPlaying())
    {
        DrawPlayOverlay(Canvas, Size);
    }
    DrawDrop(Canvas, Index, Size);

    // A press, or the wheel, makes the pane under the mouse the active one
    if (Canvas.WasPressed() || (Canvas.IsHovered() && Canvas.GetWheel() != 0.0f))
    {
        FViewport::ActivatePane(Data, Index);
    }

    if (bSplit && Index == Data.ActivePane && !Editor.IsPlaying())
    {
        Canvas.StrokeRect(FVector2(0.5f, 0.5f), Size - FVector2(0.5f, 0.5f), SUI::GetStyle().Colors.Accent, 1.0f);
    }

    // The gizmo takes the mouse first, then the navigation gizmo, then the camera and the selection
    const bool bOverNavigation = !bViewingGame && DrawNavigation(Canvas, Size);
    const bool bOpenMenu = Index == Data.ActivePane && HandlePaneInput(Canvas, bOverNavigation);

    // A click on the game gives it back the mouse that Free the Mouse took; from the next press on, the game hears it
    if (bViewingGame && Canvas.WasPressed())
    {
        Editor.GetApplication().GetSubsystem<MInput>().SetMouseFreed(false);
    }
    if (FViewport::IsMouseForGame(Editor))
    {
        Canvas.ShareInput();
    }

    // Any pane under the mouse marks what a click there would select
    FViewport::UpdateHover(Data, Editor, FViewportNavigation::ReadInput(Canvas, Editor),
        Canvas.IsHovered() && !bOverNavigation && !bViewingGame && !bToolMouse);
    return bOpenMenu;
}

bool SViewportPanel::HandlePaneInput(const SUICanvas& Canvas, bool bOverNavigation)
{
    const bool bViewingGame = Editor.IsViewingGame();
    FViewportInput Input = FViewportNavigation::ReadInput(Canvas, Editor);
    const bool bDragging = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle;

    // While a button holds the picture or the mouse flies the view, its keys fly; in Play, the Play keys still listen
    if ((bDragging && !bViewingGame) || (!Editor.IsPlaying() && Editor.GetApplication().GetSubsystem<MInput>().IsMouseCaptured()))
    {
        SUI::HoldShortcuts();
    }

    // A tool that works on the scene, such as a brush, takes the left button from the gizmo and the selection
    bToolMouse = ShareMouseWithTools(Canvas, Input, bOverNavigation);
    if (bToolMouse)
    {
        Input.bClicked = false;
        Input.bDraggingLeft = false;
    }
    const bool bOpenMenu = FViewport::HandleInput(Data, Editor, Input, bOverNavigation);

    // Flying, orbiting and panning in perspective hold the mouse, so it never hits the edge
    if (!bViewingGame)
    {
        FViewportNavigation::HoldMouse(Data, Editor, Input);
    }
    FViewportEdits::UpdatePilot(Data, Editor, bDragging || Input.Wheel != 0.0f);
    return bOpenMenu;
}

bool SViewportPanel::ShareMouseWithTools(const SUICanvas& Canvas, const FViewportInput& Input, bool bOverNavigation)
{
    // Not while the game shows, the gizmo is held, or the view moves: then the tools see the mouse elsewhere
    const bool bFree = !Editor.IsViewingGame() && Data.Drag.Part == EGizmoPart::None && !Data.bFlying && !Data.bOrbiting
        && !Data.bDiscHeld && !Input.bAlt && !Input.bDraggingRight && !Input.bDraggingMiddle;
    const FViewportPane& Pane = Data.GetPane();
    const FViewRay Ray =
        FViewportGizmo::GetRay(Pane.View.GetCameraView(), Pane.PictureSize, Input.Mouse * Data.Density);
    FToolViewInput View;
    View.RayStart = Ray.Start;
    View.RayDirection = Ray.Direction;
    View.bOver = bFree && Canvas.IsHovered() && !bOverNavigation;
    View.bHeld = bFree && Input.bDraggingLeft;
    View.bShift = SUI::IsShiftDown();
    View.bCtrl = Input.bCtrl;
    View.DeltaTime = FViewportNavigation::GetFrameSeconds(Editor);
    bool bTaken = false;
    for (const TUniquePtr<MEditorTool>& Tool : Editor.GetTools())
    {
        bTaken = Tool->HandleViewInput(View) || bTaken;
    }
    return bTaken;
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

    // The view tools over the game's own UI, so its hints never hide them
    if (const MTexture* const Picture = GetPicture(Index))
    {
        MRenderer& Renderer = Editor.GetApplication().GetSubsystem<MRenderer>();
        FViewport::SetProbePixel(Data,
            SViewOverlay::Draw(Canvas, Font, *Debug,
                Editor.GetApplication().GetRegistries().GetRegistry<MRenderViews>(), Renderer, FVector2::One() * SUI::GetPixelDensity(), Picture));
    }
}

void SViewportPanel::DrawDrop(const SUICanvas& Canvas, int32 Index, FVector2 Size)
{
    // An asset dragged from the Content Browser: each pane that can place it is outlined
    const TOptional<FString> Dragged = SUI::GetDragged(FEditorMenus::AssetDrag.GetText());
    if (!Dragged.IsSet())
    {
        if (Data.DropPreview.IsValid())
        {
            FViewport::EndDropPreview(Data);
        }
        return;
    }
    const FString Action = FViewport::DescribeDrop(Editor, Dragged.GetValue());
    const FUIDrop Drop = Action.IsEmpty() ? FUIDrop() : Canvas.GetDrop(FEditorMenus::AssetDrag.GetText(), true);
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
        Canvas.StrokeRect(FVector2(1.0f, 1.0f), Size - FVector2(1.0f, 1.0f),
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
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Accent.WithAlpha(18));
    const float Padding = SUI::Scaled(10.0f);
    const float PillWidth = SUI::MeasureText(Action, EUIFont::Text) + Padding * 2.0f;
    const float PillHeight = SUI::GetLineHeight(EUIFont::Text) + SUI::Scaled(8.0f);
    const FVector2 PillMin = FVector2((Size.X - PillWidth) * 0.5f, SUI::Scaled(12.0f));
    Canvas.FillRect(PillMin, PillMin + FVector2(PillWidth, PillHeight), Colors.Accent, PillHeight * 0.5f);
    Canvas.Text(FVector2(PillMin.X + Padding, PillMin.Y + SUI::Scaled(4.0f)), Action, Colors.Base);
}

void SViewportPanel::DrawPlayOverlay(const SUICanvas& Canvas, FVector2 Size)
{
    // An amber frame, a banner and the stats
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const FPlayOverlayView Play = FViewportDrawing::GetPlayOverlay(Data, Editor);
    Canvas.StrokeRect(FVector2(1.0f, 1.0f), Size - FVector2(1.0f, 1.0f), Colors.Warning, SUI::Scaled(2.0f));
    const SUIFontScope Font(EUIFont::Small);
    const float Width = SUI::MeasureText(Play.Banner, EUIFont::Small) + SUI::Scaled(30.0f);
    const float Height = SUI::GetLineHeight(EUIFont::Small) + SUI::Scaled(6.0f);
    const FVector2 Min = FVector2((Size.X - Width) * 0.5f, SUI::Scaled(8.0f));
    Canvas.FillRect(Min, Min + FVector2(Width, Height), FColor(40, 30, 12, 235), Height * 0.5f);
    Canvas.StrokeRect(Min, Min + FVector2(Width, Height), FColor::FromHex(0x6B5326), 1.0f, Height * 0.5f);
    Canvas.FillCircle(Min + FVector2(SUI::Scaled(12.0f), Height * 0.5f), SUI::Scaled(3.0f), Colors.Warning);
    Canvas.Text(Min + FVector2(SUI::Scaled(20.0f), SUI::Scaled(3.0f)), Play.Banner, FColor::FromHex(0xF2CC8F));
    const SUIFontScope Mono(EUIFont::MonoSmall);
    const float StatsWidth = SUI::MeasureText("entities  00000", EUIFont::MonoSmall) + SUI::Scaled(16.0f);
    const float StatsHeight = SUI::GetLineHeight(EUIFont::MonoSmall) * static_cast<float>(Play.Stats.Num()) + SUI::Scaled(12.0f);
    const FVector2 StatsMin = FVector2(Size.X - StatsWidth - SUI::Scaled(8.0f), SUI::Scaled(8.0f));
    Canvas.FillRect(StatsMin, StatsMin + FVector2(StatsWidth, StatsHeight), Colors.Chrome.WithAlpha(230), SUI::Scaled(3.0f));
    Canvas.StrokeRect(StatsMin, StatsMin + FVector2(StatsWidth, StatsHeight), Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    float Line = StatsMin.Y + SUI::Scaled(6.0f);
    for (const FString& Text : Play.Stats)
    {
        Canvas.Text(FVector2(StatsMin.X + SUI::Scaled(8.0f), Line), Text, Colors.TextMuted);
        Line += SUI::GetLineHeight(EUIFont::MonoSmall);
    }
}

void SViewportPanel::DrawOverlays(const SUICanvas& Canvas, FVector2 Size)
{
    // Made once for the pane: the renderer draws its lines and markers, the canvas its words
    const FUIColors& Colors = SUI::GetStyle().Colors;
    FViewportOverlayView& Overlay = PaneRenders[Data.CurrentPane].Overlay;
    Overlay = FViewportDrawing::GetOverlay(
        Data, Editor, Colors.Accent, Colors.TextFaint, Colors.TextMuted);
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        for (const FOverlayText& Text : Overlay.Texts)
        {
            Canvas.Text(Text.Position + FVector2(SUI::Scaled(4.0f), SUI::Scaled(3.0f)), Text.Text, Text.Color);
        }
    }

    // The gizmo of the tool on the selection: arrows, rings or boxes, with squares between the axes
    if (bToolMouse)
    {
        Overlay.GizmoShapes.Clear();
    }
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
        SUICanvas Legend(Canvas.GetOrigin(), FVector2(Size.X, FMath::Max(Size.Y - Footer, 0.0f)), EUICanvasLayer::CurrentPanel);
        SViewOverlay::DrawLegend(Legend, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Mode);
    }

    // The brightness probe reads the pixel under the mouse, as it does in Play
    const MTexture* const Picture = GetPicture(Data.CurrentPane);
    if (Debug != nullptr && Picture != nullptr)
    {
        FViewport::SetProbePixel(Data, SViewOverlay::DrawProbeUnderMouse(Canvas, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Debug,
            Editor.GetApplication().GetRegistries().GetRegistry<MRenderViews>(), Editor.GetApplication().GetSubsystem<MRenderer>(),
            FVector2::One() * SUI::GetPixelDensity(), Picture));
    }
}

bool SViewportPanel::DrawNavigation(const SUICanvas& Canvas, FVector2 Size)
{
    // A disc with the three axes as the view sees them; a click looks along that axis
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const float Radius = SUI::Scaled(NavigationRadius);
    const FVector2 Center = FVector2(SUI::Scaled(NavigationMargin) + Radius, Size.Y - SUI::Scaled(NavigationMargin) - Radius);
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float Reach = SUI::Scaled(NavigationReach);
    const bool bOverDisc = Canvas.IsHovered() && (Mouse - Center).Length() <= Radius;
    // The face lights while held, except on the 2D plane; a faint ring keeps it seen on dark pictures
    const bool bHeld = Data.bDiscHeld && Data.CurrentPane == Data.ActivePane;
    const bool bPlane = Data.GetPane().View.GetPose().bPlane;
    Canvas.FillCircle(Center, Radius, bHeld && !bPlane ? Colors.Hover.WithAlpha(190) : Colors.Chrome.WithAlpha(140));
    Canvas.StrokeCircle(Center, Radius, Colors.PopupLine.WithAlpha(120), 1.0f);
    const TArray<FNavigationBall> Balls = FViewportNavigation::GetNavigation(Data);
    const auto GetBallRadius = [](const FNavigationBall& Ball)
    {
        return SUI::Scaled(Ball.bPositive ? 7.5f : 5.5f);
    };

    // The ball under the mouse is the nearest one there, drawn last
    int32 HoveredBall = IndexNone;
    for (int32 Index = 0; Index < Balls.Num() && Canvas.IsHovered() && !bHeld; ++Index)
    {
        if ((Mouse - (Center + Balls[Index].Offset * Reach)).Length() <= GetBallRadius(Balls[Index]) + SUI::Scaled(1.0f))
        {
            HoveredBall = Index;
        }
    }
    for (const FNavigationBall& Ball : Balls)
    {
        if (Ball.bPositive)
        {
            Canvas.Line(Center, Center + Ball.Offset * Reach, FViewportGizmo::GetAxisColor(Ball.Color), 2.0f);
        }
    }
    for (int32 Index = 0; Index < Balls.Num(); ++Index)
    {
        const FNavigationBall& Ball = Balls[Index];
        const FVector2 Position = Center + Ball.Offset * Reach;
        const float BallRadius = GetBallRadius(Ball);
        const bool bHovered = Index == HoveredBall;
        const FColor Axis = FViewportGizmo::GetAxisColor(Ball.Color);
        const FColor Color = bHovered ? FColor::Lerp(Axis, FColor::White(), 0.2f) : Axis;

        // A hovered ball glows in its color; a negative one fills
        if (bHovered)
        {
            Canvas.FillCircle(Position, BallRadius + SUI::Scaled(4.0f), Axis.WithAlpha(50));
            Canvas.StrokeCircle(Position, BallRadius + SUI::Scaled(1.0f), Axis.WithAlpha(85), SUI::Scaled(2.0f));
        }
        Canvas.FillCircle(Position, BallRadius, Ball.bPositive || bHovered || Ball.bCurrent ? Color : Colors.Base.WithAlpha(230));
        Canvas.StrokeCircle(Position, BallRadius, Ball.bCurrent ? FColor::White() : Color, 1.5f);
        if (Ball.bPositive)
        {
            const SUIFontScope Font(EUIFont::Small);
            Canvas.Text(Position
                    - FVector2(SUI::MeasureText(Ball.Label, EUIFont::Small) * 0.5f, SUI::GetLineHeight(EUIFont::Small) * 0.5f),
                Ball.Label, Colors.Base);
        }
    }

    // A press on the disc holds it until the button lets go
    if (bOverDisc && Canvas.WasClicked())
    {
        FViewportNavigation::PressDisc(
            Data, HoveredBall != IndexNone ? TOptional<EEditorView>(Balls[HoveredBall].View) : TOptional<EEditorView>());
    }

    // The hovered ball names the view it picks and its key
    if (HoveredBall != IndexNone)
    {
        const FNavigationBall& Ball = Balls[HoveredBall];
        const float BallRadius = GetBallRadius(Ball);
        DrawNavigationTip(Canvas, Center + Ball.Offset * Reach + FVector2(BallRadius + SUI::Scaled(4.0f), -BallRadius),
            MEditorViewCamera::GetName(Ball.View), MEditorViewCamera::GetShortcut(Ball.View));
    }
    else if (bOverDisc && !bHeld && !bPlane)
    {
        DrawNavigationTip(Canvas, Mouse + FVector2(SUI::Scaled(12.0f), -SUI::Scaled(10.0f)), "Drag: orbit", "");
    }

    // While flying, the speed shows above the disc, so a turn of the wheel can be seen
    if (Data.bFlying)
    {
        const SUIFontScope Small(EUIFont::MonoSmall);
        const FString Speed = FViewportNavigation::GetFlySpeedLabel(Data);
        const FVector2 SpeedMin = FVector2(Center.X - Radius, Center.Y - Radius - SUI::GetLineHeight(EUIFont::MonoSmall) - SUI::Scaled(10.0f));
        const FVector2 SpeedMax = FVector2(SpeedMin.X + SUI::MeasureText(Speed) + SUI::Scaled(12.0f),
            SpeedMin.Y + SUI::GetLineHeight(EUIFont::MonoSmall) + SUI::Scaled(4.0f));
        Canvas.FillRect(SpeedMin, SpeedMax, Colors.Chrome.WithAlpha(190), SUI::Scaled(3.0f));
        Canvas.Text(SpeedMin + FVector2(SUI::Scaled(6.0f), SUI::Scaled(2.0f)), Speed, Colors.TextMuted);
    }

    // Split panes name their view beside the disc; one pane has only the bar's view control
    const bool bOverLabel = FViewport::GetPaneCount(Data) > 1
        && DrawViewLabel(Canvas, FVector2(Center.X + Radius + SUI::Scaled(8.0f), Center.Y));
    return (Mouse - Center).Length() <= Radius || bOverLabel;
}

void SViewportPanel::DrawNavigationTip(const SUICanvas& Canvas, FVector2 BottomLeft, FStringView Text, FStringView Key)
{
    // A small box above BottomLeft, kept inside the picture: the words, then the key in a key cap
    const FUIColors& Colors = SUI::GetStyle().Colors;
    const SUIFontScope Font(EUIFont::Small);
    const float Pad = SUI::Scaled(6.0f);
    const float Height = SUI::Scaled(20.0f);
    const float LineHeight = SUI::GetLineHeight(EUIFont::Small);
    const float TextWidth = SUI::MeasureText(Text);
    const float KeyWidth = Key.IsEmpty() ? 0.0f : SUI::MeasureText(Key) + SUI::Scaled(8.0f);
    const float Width = Pad * 2.0f + TextWidth + (Key.IsEmpty() ? 0.0f : SUI::Scaled(8.0f) + KeyWidth);
    const FVector2 Min = FVector2(FMath::Round(FMath::Max(FMath::Min(BottomLeft.X, Canvas.GetSize().X - Width), 0.0f)),
        FMath::Round(FMath::Max(BottomLeft.Y - Height, 0.0f)));
    const FVector2 Max = Min + FVector2(Width, Height);
    const float TextY = Min.Y + (Height - LineHeight) * 0.5f;
    Canvas.FillRect(Min, Max, Colors.Raised, SUI::Scaled(3.0f));
    Canvas.StrokeRect(Min, Max, Colors.PopupLine, 1.0f, SUI::Scaled(3.0f));
    Canvas.Text(FVector2(Min.X + Pad, TextY), Text, Colors.Text);
    if (!Key.IsEmpty())
    {
        const FVector2 KeyMin = FVector2(Min.X + Pad + TextWidth + SUI::Scaled(8.0f), Min.Y + SUI::Scaled(3.0f));
        const FVector2 KeyMax = FVector2(KeyMin.X + KeyWidth, Max.Y - SUI::Scaled(3.0f));
        Canvas.FillRect(KeyMin, KeyMax, Colors.Control, SUI::Scaled(2.0f));
        Canvas.StrokeRect(KeyMin, KeyMax, Colors.ControlLine, 1.0f, SUI::Scaled(2.0f));
        Canvas.Text(FVector2(KeyMin.X + SUI::Scaled(4.0f), TextY), Key, Colors.TextMuted);
    }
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
    const FVector2 LabelMin = FVector2(LeftMiddle.X, FMath::Round(LeftMiddle.Y - LabelHeight * 0.5f));
    const bool bHovered = Mouse.X >= LabelMin.X && Mouse.X <= LabelMin.X + LabelWidth && Mouse.Y >= LabelMin.Y
        && Mouse.Y <= LabelMin.Y + LabelHeight;
    Canvas.FillRect(LabelMin, LabelMin + FVector2(LabelWidth, LabelHeight),
        bHovered ? Colors.Hover : Colors.Chrome.WithAlpha(205), SUI::Scaled(3.0f));
    Canvas.StrokeRect(LabelMin, LabelMin + FVector2(LabelWidth, LabelHeight), Colors.ControlLine, 1.0f, SUI::Scaled(3.0f));
    Canvas.Text(LabelMin + FVector2(SUI::Scaled(8.0f), SUI::Scaled(3.0f)), Label, Colors.Text);
    const FString MenuId = FString::Format("Viewport.Views{}", Data.CurrentPane);
    if (bHovered && Canvas.WasClicked())
    {
        SUI::OpenPopupMenu(MenuId);
    }
    if (bHovered)
    {
        SUI::Tooltip(FViewportNavigation::GetMoveKeys(Data));
    }
    if (SUI::BeginPopupMenu(MenuId))
    {
        DrawMenu(FViewportMenus::BuildViewMenu(Data, Editor));
        SUI::EndPopupMenu();
    }
    return bHovered;
}
