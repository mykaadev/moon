#include "Editor/ViewportPanel/Widgets/WViewportPanelWidget.h"

#include "Application/Objects/MApplication.h"
#include "Application/Objects/MGame.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportDrawingLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportEditsLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportGizmoLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportMenusLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSnapsLibrary.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Panels/Modes/MEditorMode.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "EditorFramework/Panels/Types/FToolViewHit.h"
#include "EditorFramework/Panels/Types/FToolViewInput.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Libraries/LDebugShapesLibrary.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Registries/MRenderViewRegistry.h"
#include "Rendering/Widgets/WTextureOverlayWidget.h"
#include "Rendering/Widgets/WViewOverlayWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"

// The navigation disc in the bottom-left corner: its radius, ball reach and edge distance
static constexpr float NavigationRadius = 40.0f;
static constexpr float NavigationReach = 28.0f;
static constexpr float NavigationMargin = 6.0f;

// How far along the sight line the size of a pixel is measured again, in centimeters
static constexpr float PixelGrowthStep = 1000.0f;

WViewportPanelWidget::WViewportPanelWidget(
    MEditor& InEditor, FViewportData& InData, TArray<FViewportPaneRender>& InPaneRenders, TArray<int32>& InDrawnPanes, FViewportOverlayView& InMarks)
    : Editor(InEditor), Data(InData), PaneRenders(InPaneRenders), DrawnPanes(InDrawnPanes), Marks(InMarks)
{
}

void WViewportPanelWidget::DrawMenu(const TArray<FMenuItem>& Items)
{
    const auto Run = [this](const FMenuItem& Item, const FMenuChoice&)
    {
        return LViewportMenusLibrary::RunMenuItem(Data, Editor, Item);
    };
    WMenuListWidget::DrawAndRun(Items, Run);
}

void WViewportPanelWidget::Draw()
{
    DrawSceneStrip();
    DrawToolBar();

    // The panes in a row or a grid; the game takes the whole panel in the active pane
    const int32 Count = Editor.GetPlay().IsViewingGame() ? 1 : LViewportLibrary::GetPaneCount(Data);
    const FVector2 Room = LUILibrary::GetAvailableSize();
    const float Gap = LUILibrary::Scaled(2.0f);
    const int32 Columns = Count >= 2 ? 2 : 1;
    const int32 Rows = Count >= 4 ? 2 : 1;
    const FVector2 PaneSize = FVector2(LMathLibrary::Floor((Room.X - Gap * static_cast<float>(Columns - 1)) / static_cast<float>(Columns)),
        LMathLibrary::Floor((Room.Y - Gap * static_cast<float>(Rows - 1)) / static_cast<float>(Rows)));
    DrawnPanes.SetNum(0);
    bool bOpenMenu = false;

    // The marks are the same in every pane, so they are made once a frame
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    PaneRenders.SetNum(Data.Panes.Num());
    Marks = Editor.GetPlay().IsViewingGame() ? FViewportOverlayView() : LViewportDrawingLibrary::GetMarks(Data, Editor, Colors.Accent, Colors.TextFaint);
    for (int32 Place = 0; Place < Count; ++Place)
    {
        if (Place % Columns != 0)
        {
            LUILibrary::SameLine(Gap);
        }
        else if (Place > 0)
        {
            LUILibrary::Space(Gap);
        }
        const int32 Index = Count == 1 ? Data.ActivePane : Place;
        bOpenMenu = DrawPane(Index, PaneSize, Count > 1) || bOpenMenu;
        DrawnPanes.Add(Index);
    }
    LViewportLibrary::SelectPane(Data, Data.ActivePane);

    // The right-click menu acts on the active pane
    if (bOpenMenu)
    {
        LUILibrary::OpenPopupMenu("Viewport.Context");
    }
    if (LUILibrary::BeginPopupMenu("Viewport.Context"))
    {
        DrawMenu(LViewportMenusLibrary::BuildContextMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
}

ATextureAsset* WViewportPanelWidget::GetPicture(int32 Index) const
{
    return PaneRenders.IsValidIndex(Index) ? PaneRenders[Index].Picture.Get() : nullptr;
}

bool WViewportPanelWidget::DrawPane(int32 Index, FVector2 Size, bool bSplit)
{
    // The picture, then what lies over it: the editor's overlay or the game's own UI
    LViewportLibrary::SelectPane(Data, Index);
    const WUICanvasWidget Canvas(FString::Format("Picture{}", Index), Size);
    LViewportLibrary::BeginFrame(Data, Editor, Size, LUILibrary::GetPixelDensity());
    if (Index == Data.ActivePane)
    {
        LUILibrary::SetGameArea(Canvas.GetOrigin(), Size);
    }
    if (const ATextureAsset* const Picture = GetPicture(Index))
    {
        Canvas.Image(Picture->GetUITextureId(), FVector2::Zero(), Size);
    }
    const bool bViewingGame = Editor.GetPlay().IsViewingGame();
    if (bViewingGame)
    {
        DrawGameUI(Canvas, Index);
    }
    else
    {
        DrawOverlays(Canvas, Size);
    }

    // The textures view: every texture on the GPU, over either picture
    if (const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw())
    {
        WTextureOverlayWidget::DrawIfShown(Canvas, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Debug,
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
        LViewportLibrary::ActivatePane(Data, Index);
    }

    if (bSplit && Index == Data.ActivePane && !Editor.IsPlaying())
    {
        Canvas.StrokeRect(FVector2(0.5f, 0.5f), Size - FVector2(0.5f, 0.5f), LUILibrary::GetStyle().Colors.Accent, 1.0f);
    }

    // The gizmo takes the mouse first, then the navigation gizmo, then the camera and the selection
    const bool bOverNavigation = !bViewingGame && DrawNavigation(Canvas, Size);
    const bool bOpenMenu = Index == Data.ActivePane && HandlePaneInput(Canvas, bOverNavigation);

    // A click on the game gives it back the mouse that Free the Mouse took; from the next press on, the game hears it
    if (bViewingGame && Canvas.WasPressed())
    {
        Editor.GetApplication().GetSubsystem<SInputSubsystem>().SetMouseFreed(false);
    }
    if (LViewportLibrary::IsMouseForGame(Editor))
    {
        Canvas.ShareInput();
    }

    // Any pane under the mouse marks what a click there would select
    LViewportLibrary::UpdateHover(Data, Editor, LViewportNavigationLibrary::ReadInput(Canvas, Editor),
        Canvas.IsHovered() && !bOverNavigation && !bViewingGame && !bToolMouse);
    return bOpenMenu;
}

bool WViewportPanelWidget::HandlePaneInput(const WUICanvasWidget& Canvas, bool bOverNavigation)
{
    const bool bViewingGame = Editor.GetPlay().IsViewingGame();
    FViewportInput Input = LViewportNavigationLibrary::ReadInput(Canvas, Editor);
    const bool bDragging = Input.bDraggingLeft || Input.bDraggingRight || Input.bDraggingMiddle;

    // While a button holds the picture or the mouse flies the view, its keys fly; in Play, the Play keys still listen
    if ((bDragging && !bViewingGame) || (!Editor.IsPlaying() && Editor.GetApplication().GetSubsystem<SInputSubsystem>().IsMouseCaptured()))
    {
        LUILibrary::HoldShortcuts();
    }

    // A tool that works on the scene, such as a brush, takes the left button from the gizmo and the selection
    bToolMouse = ShareMouseWithTools(Canvas, Input, bOverNavigation);
    if (bToolMouse)
    {
        Input.bClicked = false;
        Input.bDraggingLeft = false;
    }
    const bool bOpenMenu = LViewportLibrary::HandleInput(Data, Editor, Input, bOverNavigation);

    // Flying, orbiting and panning in perspective hold the mouse, so it never hits the edge
    if (!bViewingGame)
    {
        LViewportNavigationLibrary::HoldMouse(Data, Editor, Input);
    }
    LViewportEditsLibrary::UpdatePilot(Data, Editor, bDragging || Input.Wheel != 0.0f);
    return bOpenMenu;
}

bool WViewportPanelWidget::ShareMouseWithTools(const WUICanvasWidget& Canvas, const FViewportInput& Input, bool bOverNavigation)
{
    // Not while the game shows, the gizmo is held, or the view moves: then the tools see the mouse elsewhere
    const bool bFree = !Editor.GetPlay().IsViewingGame() && Data.Drag.Part == EGizmoPart::None && !Data.bFlying && !Data.bOrbiting
        && !Data.bDiscHeld && !Input.bAlt && !Input.bDraggingRight && !Input.bDraggingMiddle;
    const FViewportPane& Pane = Data.GetPane();
    const FViewRay Ray =
        LViewportGizmoLibrary::GetRay(Pane.View.GetCameraView(), Pane.PictureSize, Input.Mouse * Data.Density);
    FToolViewInput View;
    View.RayStart = Ray.Start;
    View.RayDirection = Ray.Direction;
    View.bOver = bFree && Canvas.IsHovered() && !bOverNavigation;
    View.bHeld = bFree && Input.bDraggingLeft;
    View.bPressed = View.bHeld && !bWasHeld;
    bWasHeld = Input.bDraggingLeft;
    View.bShift = LUILibrary::IsShiftDown();
    View.bCtrl = Input.bCtrl;
    View.SnapStep = LViewportSnapsLibrary::IsOn(Data, EViewportSnap::Location) ? LViewportSnapsLibrary::GetSize(Data, EViewportSnap::Location) : 0.0f;
    View.DeltaTime = LViewportNavigationLibrary::GetFrameSeconds(Editor);
    const FCameraView Camera = Pane.View.GetCameraView();
    View.PixelSize = LViewportGizmoLibrary::GetWorldPerPixel(Camera, Pane.PictureSize, Ray.Start) * Data.Density;
    const FVector Farther = Ray.Start + Ray.Direction * PixelGrowthStep;
    View.PixelGrowth =
        (LViewportGizmoLibrary::GetWorldPerPixel(Camera, Pane.PictureSize, Farther) * Data.Density - View.PixelSize) / PixelGrowthStep;
    TOptional<TOptional<FToolViewHit>> Found;
    View.FindHit = [this, Ray, bHeld = View.bHeld, &Found]()
    {
        // All tools ask about one sight line, which waits for no file while the mouse only passes over
        if (!Found.IsSet())
        {
            Found = LViewportSceneLibrary::FindToolHit(Editor, Ray, bHeld);
        }
        return *Found;
    };
    if (Editor.UpdateDrag(View))
    {
        return true;
    }
    bool bTaken = false;
    for (const TUniquePtr<MEditorTool>& Tool : Editor.GetTools())
    {
        MEditorMode* const Active = Editor.FindActiveMode(*Tool);
        if (Tool->HandleViewInput(View) || (Active != nullptr && Active->HandleViewInput(View)))
        {
            bTaken = true;
            View.bOver = false;
            View.bHeld = false;
            View.bPressed = false;
        }
    }
    if (bTaken)
    {
        // A drag that began now follows the mouse from this frame on
        View.bHeld = bFree && Input.bDraggingLeft;
        (void)Editor.UpdateDrag(View);
    }
    return bTaken;
}

void WViewportPanelWidget::DrawGameUI(const WUICanvasWidget& Canvas, int32 Index)
{
    // The game's own picture has no overlay; its debug words and UI go over it
    PaneRenders[Data.CurrentPane].Overlay = {};
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    const FUIFont Font = Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall);
    const bool bTools = Debug != nullptr && Data.bPlayCameraShown;
    if (bTools)
    {
        LDebugShapesLibrary::DrawTexts(Debug->GetShapes(), Data.PlayView, Canvas, Font);
    }
    Editor.GetPlay().GetGame()->OnDrawUI(Canvas, Data.PlayView);
    if (!bTools)
    {
        return;
    }

    // The view tools over the game's own UI, so its hints never hide them
    if (const ATextureAsset* const Picture = GetPicture(Index))
    {
        MRenderer& Renderer = Editor.GetApplication().GetSubsystem<MRenderer>();
        LViewportLibrary::SetProbePixel(Data,
            WViewOverlayWidget::Draw(Canvas, Font, *Debug,
                Editor.GetApplication().GetRegistries().GetRegistry<MRenderViewRegistry>(), Renderer, FVector2::One() * LUILibrary::GetPixelDensity(), Picture));
    }
}

void WViewportPanelWidget::DrawDrop(const WUICanvasWidget& Canvas, int32 Index, FVector2 Size)
{
    // An asset dragged from the Content Browser: each pane that can place it is outlined
    const TOptional<FString> Dragged = LUILibrary::GetDragged(FEditorMenus::AssetDrag.GetText());
    if (!Dragged.IsSet())
    {
        if (Data.DropPreview.IsValid())
        {
            LViewportLibrary::EndDropPreview(Data);
        }
        return;
    }
    const FString Action = LViewportLibrary::DescribeDrop(Editor, Dragged.GetValue());
    const FUIDrop Drop = Action.IsEmpty() ? FUIDrop() : Canvas.GetDrop(FEditorMenus::AssetDrag.GetText(), true);
    if (Drop.bOver)
    {
        LViewportLibrary::UpdateDropPreview(Data, Editor, Drop.Payload, Canvas.GetMousePosition());
    }
    else if (Data.DropPreviewPane == Index)
    {
        LViewportLibrary::EndDropPreview(Data);
    }
    if (!Action.IsEmpty())
    {
        const FUIColors& Colors = LUILibrary::GetStyle().Colors;
        Canvas.StrokeRect(FVector2(1.0f, 1.0f), Size - FVector2(1.0f, 1.0f),
            Drop.bOver ? Colors.Accent : Colors.Accent.WithAlpha(110), Drop.bOver ? 2.0f : 1.0f);
        if (Drop.bOver)
        {
            DrawDropPill(Canvas, Size, Action);
        }
    }
    if (Drop.bDropped)
    {
        LViewportLibrary::EndDropPreview(Data);
        LViewportLibrary::ActivatePane(Data, Index);
        LViewportLibrary::Drop(Data, Editor, Drop.Payload, Canvas.GetMousePosition());

        // The keys go on with what was placed, not with the asset in the Content Browser
        Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::Viewport);
    }
}

void WViewportPanelWidget::DrawDropPill(const WUICanvasWidget& Canvas, FVector2 Size, FStringView Action)
{
    // The pane tinted, with a pill at its top
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Colors.Accent.WithAlpha(18));
    const float Padding = LUILibrary::Scaled(10.0f);
    const float PillWidth = LUILibrary::MeasureText(Action, EUIFont::Text) + Padding * 2.0f;
    const float PillHeight = LUILibrary::GetLineHeight(EUIFont::Text) + LUILibrary::Scaled(8.0f);
    const FVector2 PillMin = FVector2((Size.X - PillWidth) * 0.5f, LUILibrary::Scaled(12.0f));
    Canvas.FillRect(PillMin, PillMin + FVector2(PillWidth, PillHeight), Colors.Accent, PillHeight * 0.5f);
    Canvas.Text(FVector2(PillMin.X + Padding, PillMin.Y + LUILibrary::Scaled(4.0f)), Action, Colors.Base);
}

void WViewportPanelWidget::DrawPlayOverlay(const WUICanvasWidget& Canvas, FVector2 Size)
{
    // An amber frame
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    Canvas.StrokeRect(FVector2(1.0f, 1.0f), Size - FVector2(1.0f, 1.0f), Colors.Warning, LUILibrary::Scaled(1.0f));
}

void WViewportPanelWidget::DrawOverlays(const WUICanvasWidget& Canvas, FVector2 Size)
{
    // Made once for the pane: the renderer draws its lines and markers, the canvas its words
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    FViewportOverlayView& Overlay = PaneRenders[Data.CurrentPane].Overlay;
    Overlay = LViewportDrawingLibrary::GetOverlay(Data, Editor, Colors.Accent, Colors.TextFaint, Colors.TextMuted);
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        for (const FOverlayText& Text : Overlay.Texts)
        {
            Canvas.Text(Text.Position + FVector2(LUILibrary::Scaled(4.0f), LUILibrary::Scaled(3.0f)), Text.Text, Text.Color);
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
    const SDebugDrawSubsystem* const Debug = Editor.GetDebugDraw();
    if (const FDebugCategory* const Mode = Debug != nullptr ? Debug->FindCategory(Debug->GetMode()) : nullptr)
    {
        const float Footer = LUILibrary::Scaled(NavigationMargin * 2.0f + NavigationRadius * 2.0f);
        WUICanvasWidget Legend(Canvas.GetOrigin(), FVector2(Size.X, LMathLibrary::Max(Size.Y - Footer, 0.0f)), EUICanvasLayer::CurrentPanel);
        WViewOverlayWidget::DrawLegend(Legend, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Mode);
    }

    // The brightness probe and the magnified pixel read the pixel under the mouse, as they do in Play
    const ATextureAsset* const Picture = GetPicture(Data.CurrentPane);
    if (Debug != nullptr && Picture != nullptr)
    {
        LViewportLibrary::SetProbePixel(Data, WViewOverlayWidget::DrawUnderMouse(Canvas, Editor.GetApplication().GetUI().GetToolFont(EUIFont::MonoSmall), *Debug,
            Editor.GetApplication().GetRegistries().GetRegistry<MRenderViewRegistry>(), Editor.GetApplication().GetSubsystem<MRenderer>(),
            FVector2::One() * LUILibrary::GetPixelDensity(), Picture));
    }
}

bool WViewportPanelWidget::DrawNavigation(const WUICanvasWidget& Canvas, FVector2 Size)
{
    // A disc with the three axes as the view sees them; a click looks along that axis
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const float Radius = LUILibrary::Scaled(NavigationRadius);
    const FVector2 Center = FVector2(LUILibrary::Scaled(NavigationMargin) + Radius, Size.Y - LUILibrary::Scaled(NavigationMargin) - Radius);
    const FVector2 Mouse = Canvas.GetMousePosition();
    const float Reach = LUILibrary::Scaled(NavigationReach);
    const bool bOverDisc = Canvas.IsHovered() && (Mouse - Center).Length() <= Radius;
    // The face lights while held, except on the 2D plane; a faint ring keeps it seen on dark pictures
    const bool bHeld = Data.bDiscHeld && Data.CurrentPane == Data.ActivePane;
    const bool bPlane = Data.GetPane().View.GetPose().bPlane;
    Canvas.FillCircle(Center, Radius, bHeld && !bPlane ? Colors.Hover.WithAlpha(190) : Colors.Chrome.WithAlpha(140));
    Canvas.StrokeCircle(Center, Radius, Colors.PopupLine.WithAlpha(120), 1.0f);
    const TArray<FNavigationBall> Balls = LViewportNavigationLibrary::GetNavigation(Data);
    const auto GetBallRadius = [](const FNavigationBall& Ball)
    {
        return LUILibrary::Scaled(Ball.bPositive ? 7.5f : 5.5f);
    };

    // The ball under the mouse is the nearest one there, drawn last
    int32 HoveredBall = IndexNone;
    for (int32 Index = 0; Index < Balls.Num() && Canvas.IsHovered() && !bHeld; ++Index)
    {
        if ((Mouse - (Center + Balls[Index].Offset * Reach)).Length() <= GetBallRadius(Balls[Index]) + LUILibrary::Scaled(1.0f))
        {
            HoveredBall = Index;
        }
    }
    for (const FNavigationBall& Ball : Balls)
    {
        if (Ball.bPositive)
        {
            Canvas.Line(Center, Center + Ball.Offset * Reach, LViewportGizmoLibrary::GetAxisColor(Ball.Color), 2.0f);
        }
    }
    for (int32 Index = 0; Index < Balls.Num(); ++Index)
    {
        const FNavigationBall& Ball = Balls[Index];
        const FVector2 Position = Center + Ball.Offset * Reach;
        const float BallRadius = GetBallRadius(Ball);
        const bool bHovered = Index == HoveredBall;
        const FColor Axis = LViewportGizmoLibrary::GetAxisColor(Ball.Color);
        const FColor Color = bHovered ? FColor::Lerp(Axis, FColor::White(), 0.2f) : Axis;

        // A hovered ball glows in its color; a negative one fills
        if (bHovered)
        {
            Canvas.FillCircle(Position, BallRadius + LUILibrary::Scaled(4.0f), Axis.WithAlpha(50));
            Canvas.StrokeCircle(Position, BallRadius + LUILibrary::Scaled(1.0f), Axis.WithAlpha(85), LUILibrary::Scaled(2.0f));
        }
        Canvas.FillCircle(Position, BallRadius, Ball.bPositive || bHovered || Ball.bCurrent ? Color : Colors.Base.WithAlpha(230));
        Canvas.StrokeCircle(Position, BallRadius, Ball.bCurrent ? FColor::White() : Color, 1.5f);
        if (Ball.bPositive)
        {
            const MUIFontScope Font(EUIFont::Small);
            Canvas.Text(Position
                    - FVector2(LUILibrary::MeasureText(Ball.Label, EUIFont::Small) * 0.5f, LUILibrary::GetLineHeight(EUIFont::Small) * 0.5f),
                Ball.Label, Colors.Base);
        }
    }

    // A press on the disc holds it until the button lets go
    if (bOverDisc && Canvas.WasClicked())
    {
        LViewportNavigationLibrary::PressDisc(
            Data, HoveredBall != IndexNone ? TOptional<EEditorView>(Balls[HoveredBall].View) : TOptional<EEditorView>());
    }

    // The hovered ball names the view it picks and its key
    if (HoveredBall != IndexNone)
    {
        const FNavigationBall& Ball = Balls[HoveredBall];
        const float BallRadius = GetBallRadius(Ball);
        DrawNavigationTip(Canvas, Center + Ball.Offset * Reach + FVector2(BallRadius + LUILibrary::Scaled(4.0f), -BallRadius),
            MEditorViewCamera::GetName(Ball.View), MEditorViewCamera::GetShortcut(Ball.View));
    }
    else if (bOverDisc && !bHeld && !bPlane)
    {
        DrawNavigationTip(Canvas, Mouse + FVector2(LUILibrary::Scaled(12.0f), -LUILibrary::Scaled(10.0f)), "Drag: orbit", "");
    }

    // While flying, the speed shows above the disc, so a turn of the wheel can be seen
    if (Data.bFlying)
    {
        const MUIFontScope Small(EUIFont::MonoSmall);
        const FString Speed = LViewportNavigationLibrary::GetFlySpeedLabel(Data);
        const FVector2 SpeedMin = FVector2(Center.X - Radius, Center.Y - Radius - LUILibrary::GetLineHeight(EUIFont::MonoSmall) - LUILibrary::Scaled(10.0f));
        const FVector2 SpeedMax = FVector2(SpeedMin.X + LUILibrary::MeasureText(Speed) + LUILibrary::Scaled(12.0f),
            SpeedMin.Y + LUILibrary::GetLineHeight(EUIFont::MonoSmall) + LUILibrary::Scaled(4.0f));
        Canvas.FillRect(SpeedMin, SpeedMax, Colors.Chrome.WithAlpha(190), LUILibrary::Scaled(3.0f));
        Canvas.Text(SpeedMin + FVector2(LUILibrary::Scaled(6.0f), LUILibrary::Scaled(2.0f)), Speed, Colors.TextMuted);
    }

    // Split panes name their view beside the disc; one pane has only the bar's view control
    const bool bOverLabel = LViewportLibrary::GetPaneCount(Data) > 1
        && DrawViewLabel(Canvas, FVector2(Center.X + Radius + LUILibrary::Scaled(8.0f), Center.Y));
    return (Mouse - Center).Length() <= Radius || bOverLabel;
}

void WViewportPanelWidget::DrawNavigationTip(const WUICanvasWidget& Canvas, FVector2 BottomLeft, FStringView Text, FStringView Key)
{
    // A small box above BottomLeft, kept inside the picture: the words, then the key in a key cap
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const MUIFontScope Font(EUIFont::Small);
    const float Pad = LUILibrary::Scaled(6.0f);
    const float Height = LUILibrary::Scaled(20.0f);
    const float LineHeight = LUILibrary::GetLineHeight(EUIFont::Small);
    const float TextWidth = LUILibrary::MeasureText(Text);
    const float KeyWidth = Key.IsEmpty() ? 0.0f : LUILibrary::MeasureText(Key) + LUILibrary::Scaled(8.0f);
    const float Width = Pad * 2.0f + TextWidth + (Key.IsEmpty() ? 0.0f : LUILibrary::Scaled(8.0f) + KeyWidth);
    const FVector2 Min = FVector2(LMathLibrary::Round(LMathLibrary::Max(LMathLibrary::Min(BottomLeft.X, Canvas.GetSize().X - Width), 0.0f)),
        LMathLibrary::Round(LMathLibrary::Max(BottomLeft.Y - Height, 0.0f)));
    const FVector2 Max = Min + FVector2(Width, Height);
    const float TextY = Min.Y + (Height - LineHeight) * 0.5f;
    Canvas.FillRect(Min, Max, Colors.Raised, LUILibrary::Scaled(3.0f));
    Canvas.StrokeRect(Min, Max, Colors.PopupLine, 1.0f, LUILibrary::Scaled(3.0f));
    Canvas.Text(FVector2(Min.X + Pad, TextY), Text, Colors.Text);
    if (!Key.IsEmpty())
    {
        const FVector2 KeyMin = FVector2(Min.X + Pad + TextWidth + LUILibrary::Scaled(8.0f), Min.Y + LUILibrary::Scaled(3.0f));
        const FVector2 KeyMax = FVector2(KeyMin.X + KeyWidth, Max.Y - LUILibrary::Scaled(3.0f));
        Canvas.FillRect(KeyMin, KeyMax, Colors.Control, LUILibrary::Scaled(2.0f));
        Canvas.StrokeRect(KeyMin, KeyMax, Colors.ControlLine, 1.0f, LUILibrary::Scaled(2.0f));
        Canvas.Text(FVector2(KeyMin.X + LUILibrary::Scaled(4.0f), TextY), Key, Colors.TextMuted);
    }
}

bool WViewportPanelWidget::DrawViewLabel(const WUICanvasWidget& Canvas, FVector2 LeftMiddle)
{
    // The view's name, which opens this pane's view menu
    const FUIColors& Colors = LUILibrary::GetStyle().Colors;
    const FVector2 Mouse = Canvas.GetMousePosition();
    const FString Label = FString::Format("{}  {}", LViewportNavigationLibrary::GetViewLabel(Data), LUILibrary::IconText(EUIIcon::ChevronDown));
    const MUIFontScope Font(EUIFont::Text);
    const float LabelWidth = LUILibrary::MeasureText(Label) + LUILibrary::Scaled(16.0f);
    const float LabelHeight = LUILibrary::GetLineHeight(EUIFont::Text) + LUILibrary::Scaled(6.0f);
    const FVector2 LabelMin = FVector2(LeftMiddle.X, LMathLibrary::Round(LeftMiddle.Y - LabelHeight * 0.5f));
    const bool bHovered = Mouse.X >= LabelMin.X && Mouse.X <= LabelMin.X + LabelWidth && Mouse.Y >= LabelMin.Y
        && Mouse.Y <= LabelMin.Y + LabelHeight;
    Canvas.FillRect(LabelMin, LabelMin + FVector2(LabelWidth, LabelHeight),
        bHovered ? Colors.Hover : Colors.Chrome.WithAlpha(205), LUILibrary::Scaled(3.0f));
    Canvas.StrokeRect(LabelMin, LabelMin + FVector2(LabelWidth, LabelHeight), Colors.ControlLine, 1.0f, LUILibrary::Scaled(3.0f));
    Canvas.Text(LabelMin + FVector2(LUILibrary::Scaled(8.0f), LUILibrary::Scaled(3.0f)), Label, Colors.Text);
    const FString MenuId = FString::Format("Viewport.Views{}", Data.CurrentPane);
    if (bHovered && Canvas.WasClicked())
    {
        LUILibrary::OpenPopupMenu(MenuId);
    }
    if (bHovered)
    {
        LUILibrary::Tooltip(LViewportNavigationLibrary::GetMoveKeys(Data));
    }
    if (LUILibrary::BeginPopupMenu(MenuId))
    {
        DrawMenu(LViewportMenusLibrary::BuildViewMenu(Data, Editor));
        LUILibrary::EndPopupMenu();
    }
    return bHovered;
}
