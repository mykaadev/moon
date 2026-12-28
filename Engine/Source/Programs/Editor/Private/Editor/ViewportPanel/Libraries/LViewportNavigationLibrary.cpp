#include "Editor/ViewportPanel/Libraries/LViewportNavigationLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewBookmarksLibrary.h"
#include "Editor/ViewportPanel/Libraries/LViewportSceneLibrary.h"
#include "EditorFramework/EditorSettings/Types/FEditorSettings.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Components/CCameraComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

// The range of the flying speed in centimeters per second, and the wheel step
static constexpr float MinimumFlySpeed = 10.0f;
static constexpr float MaximumFlySpeed = 200000.0f;
static constexpr float FlySpeedStep = 1.25f;

// How much faster flying is with Shift held
static constexpr float FastFlight = 3.0f;

// The fewest frames a second the view's moves assume, so a stall does not throw the view far
static constexpr float SlowestFrameRate = 30.0f;

// How far the mouse moves, in UI pixels, before a press on the disc is a drag
static constexpr float DragDistance = 3.0f;

void LViewportNavigationLibrary::Navigate(FViewportData& Data, MEditor& Editor, MWorld& World, const FViewportInput& Input)
{
    FViewportPane& Pane = Data.GetPane();
    const FVector2 Delta = Input.Delta * Data.Density;
    const FVector2 Mouse = Input.Mouse * Data.Density;
    if (Data.bDiscHeld)
    {
        DragDisc(Data, Input);
        return;
    }

    // Alt and a left drag past a few pixels in an axis view turns it into a perspective view
    const bool bGizmoHeld = Data.Drag.Part != EGizmoPart::None;
    const FEditorViewPose& Pose = Pane.View.GetPose();
    const bool bAltDrag = Input.bAlt && Input.bDraggingLeft && !bGizmoHeld;
    Data.PressTravel = bAltDrag ? Data.PressTravel + Input.Delta.Length() : 0.0f;
    if (Pose.IsOrthographic() && !Pose.bPlane && bAltDrag && Data.PressTravel >= DragDistance)
    {
        Pane.View.TurnToPerspective(Pane.PictureSize);
    }

    // Orthographic: right or middle button pans, Alt with the left on the 2D plane
    if (Pane.View.GetPose().IsOrthographic())
    {
        if (Data.bFlying || Data.bOrbiting)
        {
            StopNavigating(Data, Editor);
        }
        Data.bFlew = false;
        if (Input.bDraggingRight || Input.bDraggingMiddle || (bAltDrag && Pose.bPlane))
        {
            Pane.View.Pan(Delta, Pane.PictureSize);
        }
        if (Input.Wheel != 0.0f)
        {
            Pane.View.Zoom(Input.Wheel, Mouse, Pane.PictureSize);
        }
        return;
    }

    // The right button held looks around and flies; neither starts while the gizmo is held
    if (Input.bDraggingRight && (Data.bFlying || !bGizmoHeld))
    {
        Fly(Data, Editor, Delta, Input.Wheel);
        return;
    }
    if (Data.bFlying)
    {
        StopNavigating(Data, Editor);
    }

    // Alt and the left button orbit around the point under the mouse where the press began
    const bool bOrbiting = Input.bDraggingLeft && (Data.bOrbiting || (Input.bAlt && !bGizmoHeld));
    if (bOrbiting && !Data.bOrbiting)
    {
        Data.OrbitPivot = LViewportSceneLibrary::FindPlacePoint(Data, Editor, World, Mouse);
    }
    Data.bOrbiting = bOrbiting;
    if (Data.bOrbiting)
    {
        Pane.View.Orbit(Delta, Data.OrbitPivot);
    }
    if (Input.bDraggingMiddle)
    {
        Pane.View.Pan(Delta, Pane.PictureSize);
    }
    if (Input.Wheel != 0.0f)
    {
        Pane.View.Zoom(Input.Wheel, Mouse, Pane.PictureSize);
    }
}

void LViewportNavigationLibrary::Fly(FViewportData& Data, MEditor& Editor, FVector2 Delta, float Wheel)
{
    if (!Data.bFlying)
    {
        // Every view starts a flight at the speed last kept, so a change in one reaches the others
        Data.bFlying = true;
        Data.bFlew = false;
        Data.FlySpeed = ReadSavedFlySpeed(Editor);
    }
    const auto Axis = [](FStringView Positive, FStringView Negative)
    {
        return (LUILibrary::IsKeyDown(Positive) ? 1.0f : 0.0f) - (LUILibrary::IsKeyDown(Negative) ? 1.0f : 0.0f);
    };
    const FVector Move = FVector(Axis("W", "S"), Axis("D", "A"), Axis("E", "Q"));
    if (Move.LengthSquared() > 0.0f)
    {
        const float Speed = Data.FlySpeed * (LUILibrary::IsShiftDown() ? FastFlight : 1.0f);
        Data.GetPane().View.Fly(Move.GetSafeNormal() * (Speed * GetFrameSeconds(Editor)));
        Data.bFlew = true;
    }
    if (Delta.X != 0.0f || Delta.Y != 0.0f)
    {
        Data.GetPane().View.Look(Delta);
    }
    if (Wheel != 0.0f)
    {
        ChangeFlySpeed(Data, Wheel);
        Data.bFlew = true;
    }
}

void LViewportNavigationLibrary::PressDisc(FViewportData& Data, TOptional<EEditorView> Ball)
{
    Data.bDiscHeld = true;
    Data.DiscBall = Ball;
    Data.PressTravel = 0.0f;
}

void LViewportNavigationLibrary::ReleaseDisc(FViewportData& Data)
{
    Data.bDiscHeld = false;
    Data.DiscBall.Reset();
    Data.PressTravel = 0.0f;
    Data.bOrbiting = false;
}

void LViewportNavigationLibrary::DragDisc(FViewportData& Data, const FViewportInput& Input)
{
    FViewportPane& Pane = Data.GetPane();

    // Let go: a press on a ball that never became a drag looks along its axis
    if (!Input.bDraggingLeft && !Input.bClicked)
    {
        if (Data.PressTravel < DragDistance && Data.DiscBall.IsSet())
        {
            Pane.View.SwitchView(Data.DiscBall.GetValue(), Pane.PictureSize);
        }
        ReleaseDisc(Data);
        return;
    }

    // A drag orbits around the middle of the picture, in perspective; the 2D plane stays as it is
    Data.PressTravel += Input.Delta.Length();
    if (Data.PressTravel < DragDistance || Pane.View.GetPose().bPlane)
    {
        return;
    }
    if (!Data.bOrbiting)
    {
        Pane.View.TurnToPerspective(Pane.PictureSize);
        Data.OrbitPivot = Pane.View.GetPose().Target;
        Data.bOrbiting = true;
    }
    Pane.View.Orbit(Input.Delta * Data.Density, Data.OrbitPivot);
}

FViewportInput LViewportNavigationLibrary::ReadInput(const WUICanvasWidget& Canvas, MEditor& Editor)
{
    const SInputSubsystem& Devices = Editor.GetApplication().GetSubsystem<SInputSubsystem>();
    FViewportInput Input;
    Input.Mouse = Canvas.GetMousePosition();
    Input.Delta = Devices.IsMouseCaptured() ? Devices.GetMouseMotion() : Canvas.GetMouseDelta();
    Input.Wheel = Canvas.GetWheel();
    Input.bClicked = Canvas.WasClicked();
    Input.bRightClicked = Canvas.WasRightClicked();
    Input.bDraggingLeft = Canvas.IsDragging(EUIMouseButton::Left);
    Input.bDraggingRight = Canvas.IsDragging(EUIMouseButton::Right);
    Input.bDraggingMiddle = Canvas.IsDragging(EUIMouseButton::Middle);
    Input.bCtrl = LUILibrary::IsCtrlDown();
    Input.bAlt = LUILibrary::IsAltDown();
    return Input;
}

void LViewportNavigationLibrary::HoldMouse(const FViewportData& Data, MEditor& Editor, const FViewportInput& Input)
{
    if (WantsMouseCapture(Data, Input))
    {
        Editor.GetApplication().GetSubsystem<SInputSubsystem>().CaptureMouse();
    }
}

bool LViewportNavigationLibrary::WantsMouseCapture(const FViewportData& Data, const FViewportInput& Input)
{
    return !Data.GetPane().View.GetPose().IsOrthographic() && (Data.bFlying || Data.bOrbiting || Input.bDraggingMiddle);
}

void LViewportNavigationLibrary::StopNavigating(FViewportData& Data, MEditor& Editor)
{
    Data.bFlying = false;
    Data.bOrbiting = false;
    ReleaseDisc(Data);

    // Saving writes the settings file, so the speed is kept once, when the wheel changed it
    if (Data.bFlySpeedChanged)
    {
        SetFlySpeed(Data, Editor, Data.FlySpeed);
    }
}

void LViewportNavigationLibrary::ChangeFlySpeed(FViewportData& Data, float Steps)
{
    const float Speed = ClampFlySpeed(Data.FlySpeed * LMathLibrary::Pow(FlySpeedStep, Steps));
    Data.bFlySpeedChanged = Data.bFlySpeedChanged || Speed != Data.FlySpeed;
    Data.FlySpeed = Speed;
}

void LViewportNavigationLibrary::SetFlySpeed(FViewportData& Data, MEditor& Editor, float Speed)
{
    Data.FlySpeed = ClampFlySpeed(Speed);
    Data.bFlySpeedChanged = false;
    Editor.GetApplication().SetUserSetting("editor.FlySpeed", FString::Format("{}", Data.FlySpeed));
}

float LViewportNavigationLibrary::ClampFlySpeed(float Speed)
{
    return LMathLibrary::Clamp(Speed, MinimumFlySpeed, MaximumFlySpeed);
}

float LViewportNavigationLibrary::GetFrameSeconds(MEditor& Editor)
{
    // An automated run steps by the fixed step, so its pictures do not depend on the machine's speed
    MApplication& Application = Editor.GetApplication();
    if (Application.GetCommandLine().HasFlag("ExitAfterFrames"))
    {
        return Application.GetFixedDeltaTime();
    }
    return 1.0f / LMathLibrary::Max(Application.GetFrameRate(), SlowestFrameRate);
}

void LViewportNavigationLibrary::TakeView(FViewportData& Data, MEditor& Editor)
{
    FViewportPane& Pane = Data.GetPane();
    if (Editor.GetDocumentSerial() == Data.SeenOpenCount)
    {
        return;
    }
    Data.SeenOpenCount = Editor.GetDocumentSerial();
    SetPlaneView(Data, Editor);

    // A scene with meshes shows them in perspective: through its game camera, else from above
    MWorld& Shown = Editor.GetShownWorld();
    if (LViewportSceneLibrary::HasMeshes(Shown))
    {
        Shown.RefreshTransforms();
        Pane.View.SwitchView(EEditorView::Perspective, Pane.PictureSize);
        FEditorViewPose Pose = Pane.View.GetPose();
        Pose.Yaw = FEditorViewPose().Yaw;
        Pose.Pitch = FEditorViewPose().Pitch;
        Pane.View.MoveTo(Pose);
        const FEntity GameCamera = Shown.FindViewCamera();
        if (GameCamera.IsValid() && GameCamera.GetComponent<CCameraComponent>().Projection == ECameraProjection::Perspective)
        {
            const FTransform& Placed = GameCamera.GetComponent<CTransformComponent>().World;
            Pane.View.LookFrom(Placed.Location, Placed.Rotation.RotateVector(FVector::Forward()));
            return;
        }
        LookWhenSized(Data, [&Data, &Editor]()
        {
            MWorld& World = Editor.GetShownWorld();
            World.RefreshTransforms();
            FVector Min;
            FVector Max;
            if (LViewportSceneLibrary::GetMeshBounds(Editor, World, Min, Max))
            {
                Data.GetPane().View.Frame(Min, Max, Data.GetPane().PictureSize, false);
            }
        });
    }

    // A prefab of sprites is seen on its own: the view fits everything in it
    else if (Editor.GetActiveFile().IsPrefab())
    {
        LookWhenSized(Data, [&Data, &Editor]()
        {
            MWorld& World = Editor.GetShownWorld();
            World.RefreshTransforms();
            TArray<FEntity> Roots;
            World.Each<CTransformComponent>([&Roots](FEntity Entity, const CTransformComponent&)
            {
                if (!Entity.GetParent().IsValid())
                {
                    Roots.Add(Entity);
                }
            });
            FVector Min;
            FVector Max;
            bool bLoading = false;
            if (LViewportSceneLibrary::GetBounds(Editor, Roots, Min, Max, bLoading))
            {
                Data.GetPane().View.Frame(Min, Max, Data.GetPane().PictureSize, false);
            }
        });
    }
}

void LViewportNavigationLibrary::LookWhenSized(FViewportData& Data, TFunction<void()> Look)
{
    if (Data.GetPane().PictureSize.X >= 1.0f && Data.GetPane().PictureSize.Y >= 1.0f)
    {
        Look();
        return;
    }
    Data.WaitingLook = MoveTemp(Look);
}

void LViewportNavigationLibrary::RunWaitingLook(FViewportData& Data)
{
    if (!Data.WaitingLook.IsSet() || Data.GetPane().PictureSize.X < 1.0f || Data.GetPane().PictureSize.Y < 1.0f)
    {
        return;
    }
    const TFunction<void()> Look = MoveTemp(Data.WaitingLook);
    Data.WaitingLook.Reset();
    Look();
}

void LViewportNavigationLibrary::SetPlaneView(FViewportData& Data, MEditor& Editor)
{
    const FEntity SceneSettings = Editor.GetActiveFile().GetSettings();
    const bool bSide = SceneSettings.IsValid() && SceneSettings.GetComponent<CSceneSettingsComponent>().Plane == EScenePlane::Side;
    Data.GetPane().View.ShowPlane(bSide ? EEditorView::Front : EEditorView::Top, Data.GetPane().PictureSize);
}

void LViewportNavigationLibrary::FocusSelection(FViewportData& Data, MEditor& Editor, bool bSmooth)
{
    FViewportPane& Pane = Data.GetPane();
    // The picture and mesh sizes decide how near the view goes, so focus waits for them
    FVector Min;
    FVector Max;
    bool bLoading = false;
    const TArray<FEntity> Selected = Editor.GetSelectedEntities();
    const bool bFound = LViewportSceneLibrary::GetBounds(Editor, Selected, Min, Max, bLoading);
    if (Pane.PictureSize.X < 1.0f || Pane.PictureSize.Y < 1.0f || bLoading)
    {
        Data.WaitingLook = [&Data, &Editor, bSmooth]()
        {
            FocusSelection(Data, Editor, bSmooth);
        };
        return;
    }
    if (bFound)
    {
        Pane.View.Frame(Min, Max, Pane.PictureSize, bSmooth);
    }
}

TResult<FCommandResult> LViewportNavigationLibrary::GoToBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    const MSceneDocument& Document = Editor.GetActiveFile();
    const TOptional<FEditorViewPose> Saved = LViewBookmarksLibrary::Find(Data.Bookmarks, Document.GetReference(), Slot);
    if (!Saved.IsSet())
    {
        return MakeError("{} has no bookmark {}: Ctrl Shift {} keeps one.", Document.GetName(), Slot, Slot);
    }
    Data.GetPane().View.MoveTo(Saved.GetValue());
    return FCommandResult();
}

TArray<FNavigationBall> LViewportNavigationLibrary::GetNavigation(const FViewportData& Data)
{
    const FViewportPane& Pane = Data.GetPane();
    struct FBall
    {
        FVector Axis;
        int32 Color;
        bool bPositive;
        EEditorView View;
        FStringView Label;
    };
    static constexpr FBall Balls[] = {
        {FVector(1.0f, 0.0f, 0.0f), 0, true, EEditorView::Back, "X"},
        {FVector(0.0f, 1.0f, 0.0f), 1, true, EEditorView::Right, "Y"},
        {FVector(0.0f, 0.0f, 1.0f), 2, true, EEditorView::Top, "Z"},
        {FVector(-1.0f, 0.0f, 0.0f), 0, false, EEditorView::Front, ""},
        {FVector(0.0f, -1.0f, 0.0f), 1, false, EEditorView::Left, ""},
        {FVector(0.0f, 0.0f, -1.0f), 2, false, EEditorView::Bottom, ""},
    };
    const FEditorViewPose& Pose = Pane.View.GetPose();
    const FVector Right = Pose.GetRight();
    const FVector Up = Pose.GetUp();
    const FVector Forward = Pose.GetForward();
    TArray<const FBall*> Order;
    for (const FBall& Ball : Balls)
    {
        Order.Add(&Ball);
    }

    // The far balls first, so the near ones cover them
    const auto IsFarther = [&Forward](const FBall* Left, const FBall* RightBall)
    {
        return FVector::DotProduct(Left->Axis, Forward) > FVector::DotProduct(RightBall->Axis, Forward);
    };
    Order.Sort(IsFarther);

    // The current view's ball picks the opposite side, whose ball hides right behind it
    TArray<FNavigationBall> Result;
    for (const FBall* Ball : Order)
    {
        const bool bCurrent = Pose.View == Ball->View && !Pose.bPlane && !Data.Piloted.IsValid();
        const FBall& Opposite = Balls[(Ball - Balls + 3) % 6];
        FNavigationBall Shown;
        Shown.Offset = FVector2(FVector::DotProduct(Ball->Axis, Right), -FVector::DotProduct(Ball->Axis, Up));
        Shown.Color = Ball->Color;
        Shown.bPositive = Ball->bPositive;
        Shown.Label = FString(Ball->Label);
        Shown.View = bCurrent ? Opposite.View : Ball->View;
        Shown.bCurrent = bCurrent;
        Result.Add(MoveTemp(Shown));
    }
    return Result;
}

FString LViewportNavigationLibrary::GetViewLabel(const FViewportData& Data)
{
    const FEditorViewPose& Pose = Data.GetPane().View.GetPose();
    return FString::Format("{}  {}", Pose.bPlane ? FStringView("2D Plane") : MEditorViewCamera::GetName(Pose.View),
        LUILibrary::IconText(EUIIcon::ChevronDown));
}

FString LViewportNavigationLibrary::GetFlySpeedLabel(const FViewportData& Data)
{
    return FString::Format("{:.1f} m/s", Data.FlySpeed / 100.0f);
}

FStringView LViewportNavigationLibrary::GetMoveKeys(const FViewportData& Data)
{
    const FEditorViewPose& Pose = Data.GetPane().View.GetPose();
    if (Pose.bPlane)
    {
        return "Right-drag or Alt-drag: pan \xC2\xB7 Wheel: zoom";
    }
    if (Pose.IsOrthographic())
    {
        return "Right-drag: pan \xC2\xB7 Alt-drag: orbit \xC2\xB7 Wheel: zoom";
    }
    return "Right-drag + WASD: fly \xC2\xB7 Alt-drag: orbit \xC2\xB7 Wheel: zoom";
}

float LViewportNavigationLibrary::ReadSavedFlySpeed(MEditor& Editor)
{
    return ClampFlySpeed(Editor.GetApplication().GetSubsystem<MSettingRegistry>().GetSettings<FEditorSettings>().FlySpeed);
}
