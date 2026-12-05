#include "ViewportPanel/Library/FViewportNavigation.h"

#include "Application/MApplication.h"
#include "Components/Data/Components.h"
#include "MEditor.h"
#include "Scenes/MSceneDocument.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewBookmarks.h"
#include "ViewportPanel/Library/FViewportScene.h"

#include <cmath>

// The range of the flying speed, in centimeters per second, and how much faster one step of the wheel makes it
static constexpr float MinimumFlySpeed = 10.0f;
static constexpr float MaximumFlySpeed = 200000.0f;
static constexpr float FlySpeedStep = 1.25f;

// How much faster flying is with Shift held
static constexpr float FastFlight = 3.0f;

// The fewest frames a second the view's moves assume, so a stall does not throw the view far
static constexpr float SlowestFrameRate = 30.0f;

void FViewportNavigation::Navigate(FViewportData& Data, MEditor& Editor, const FViewportInput& Input)
{
    const FVector2 Delta = Input.Delta * Data.Density;
    const FVector2 Mouse = Input.Mouse * Data.Density;

    // Not while the game's camera shows. Orthographic: the right or middle button pans, the wheel zooms toward the mouse
    if (Editor.IsViewingGame() || Data.View.GetPose().IsOrthographic())
    {
        if (Data.bFlying || Data.bOrbiting)
        {
            StopNavigating(Data, Editor);
        }
        Data.bFlew = false;
        if (Editor.IsViewingGame())
        {
            return;
        }
        if (Input.bDraggingRight || Input.bDraggingMiddle)
        {
            Data.View.Pan(Delta, Data.PictureSize);
        }
        if (Input.Wheel != 0.0f)
        {
            Data.View.Zoom(Input.Wheel, Mouse, Data.PictureSize);
        }
        return;
    }

    // The right button held looks around and flies; the keys come from the UI, which has the keyboard while the button is held.
    // Neither a flight nor an orbit starts while the gizmo is held
    const bool bGizmoHeld = Data.Drag.Part != EGizmoPart::None;
    if (Input.bDraggingRight && (Data.bFlying || !bGizmoHeld))
    {
        if (!Data.bFlying)
        {
            Data.bFlying = true;
            Data.bFlew = false;
        }
        const auto Axis = [](FStringView Positive, FStringView Negative)
        {
            return (SUI::IsKeyDown(Positive) ? 1.0f : 0.0f) - (SUI::IsKeyDown(Negative) ? 1.0f : 0.0f);
        };
        const FVector Move{Axis("W", "S"), Axis("D", "A"), Axis("E", "Q")};
        if (Move.LengthSquared() > 0.0f)
        {
            const float Speed = Data.FlySpeed * (SUI::IsShiftDown() ? FastFlight : 1.0f);
            Data.View.Fly(Move.GetSafeNormal() * (Speed * GetFrameSeconds(Editor)));
            Data.bFlew = true;
        }
        if (Delta.X != 0.0f || Delta.Y != 0.0f)
        {
            Data.View.Look(Delta);
        }
        if (Input.Wheel != 0.0f)
        {
            ChangeFlySpeed(Data, Input.Wheel);
            Data.bFlew = true;
        }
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
        Data.OrbitPivot = FViewportScene::FindPlacePoint(Data, Editor, Mouse);
    }
    Data.bOrbiting = bOrbiting;
    if (Data.bOrbiting)
    {
        Data.View.Orbit(Delta, Data.OrbitPivot);
    }
    if (Input.bDraggingMiddle)
    {
        Data.View.Pan(Delta, Data.PictureSize);
    }
    if (Input.Wheel != 0.0f)
    {
        Data.View.Zoom(Input.Wheel, Mouse, Data.PictureSize);
    }
}

void FViewportNavigation::StopNavigating(FViewportData& Data, MEditor& Editor)
{
    Data.bFlying = false;
    Data.bOrbiting = false;

    // Saving writes the settings file, so the speed is kept once, when the wheel changed it
    if (Data.bFlySpeedChanged)
    {
        Data.bFlySpeedChanged = false;
        Editor.GetApplication().SetUserSetting("editor.FlySpeed", FString::Format("{}", Data.FlySpeed));
    }
}

void FViewportNavigation::ChangeFlySpeed(FViewportData& Data, float Steps)
{
    const float Speed = ClampFlySpeed(Data.FlySpeed * std::pow(FlySpeedStep, Steps));
    Data.bFlySpeedChanged = Data.bFlySpeedChanged || Speed != Data.FlySpeed;
    Data.FlySpeed = Speed;
}

float FViewportNavigation::ClampFlySpeed(float Speed)
{
    return FMath::Clamp(Speed, MinimumFlySpeed, MaximumFlySpeed);
}

float FViewportNavigation::GetFrameSeconds(MEditor& Editor)
{
    return 1.0f / FMath::Max(Editor.GetApplication().GetFrameRate(), SlowestFrameRate);
}

void FViewportNavigation::TakeView(FViewportData& Data, MEditor& Editor)
{
    if (Editor.GetDocumentSerial() == Data.SeenOpenCount)
    {
        return;
    }
    Data.SeenOpenCount = Editor.GetDocumentSerial();
    SetPlaneView(Data, Editor);

    // A scene with meshes shows them in perspective: through its game camera, as the game starts, or else from above and aside
    MWorld& Shown = Editor.GetShownWorld();
    if (FViewportScene::HasMeshes(Shown))
    {
        Shown.RefreshTransforms();
        Data.View.SwitchView(EEditorView::Perspective, Data.PictureSize);
        FEditorViewPose Pose = Data.View.GetPose();
        Pose.Yaw = FEditorViewPose{}.Yaw;
        Pose.Pitch = FEditorViewPose{}.Pitch;
        Data.View.MoveTo(Pose);
        const MEntity GameCamera = Shown.FindViewCamera();
        if (GameCamera.IsValid() && GameCamera.Get<FCameraComponent>().Projection == ECameraProjection::Perspective)
        {
            const FTransform& Placed = GameCamera.Get<FTransformComponent>().World;
            Data.View.LookFrom(Placed.Location, Placed.Rotation.RotateVector(FVector::Forward()));
            return;
        }
        LookWhenSized(Data, [&Data, &Editor]()
        {
            MWorld& World = Editor.GetShownWorld();
            World.RefreshTransforms();
            FVector Min;
            FVector Max;
            if (FViewportScene::GetMeshBounds(Editor, World, Min, Max))
            {
                Data.View.Frame(Min, Max, Data.PictureSize, false);
            }
        });
    }

    // A prefab of sprites is seen on its own: the view fits everything in it
    else if (Editor.GetScene().IsPrefab())
    {
        LookWhenSized(Data, [&Data, &Editor]()
        {
            MWorld& World = Editor.GetShownWorld();
            World.RefreshTransforms();
            TArray<MEntity> Roots;
            World.Each<FTransformComponent>([&Roots](MEntity Entity, const FTransformComponent&)
            {
                if (!Entity.GetParent().IsValid())
                {
                    Roots.Add(Entity);
                }
            });
            FVector Min;
            FVector Max;
            bool bLoading = false;
            if (FViewportScene::GetBounds(Editor, Roots, Min, Max, bLoading))
            {
                Data.View.Frame(Min, Max, Data.PictureSize, false);
            }
        });
    }
}

void FViewportNavigation::LookWhenSized(FViewportData& Data, TFunction<void()> Look)
{
    if (Data.PictureSize.X >= 1.0f && Data.PictureSize.Y >= 1.0f)
    {
        Look();
        return;
    }
    Data.WaitingLook = MoveTemp(Look);
}

void FViewportNavigation::RunWaitingLook(FViewportData& Data)
{
    if (!Data.WaitingLook.IsSet() || Data.PictureSize.X < 1.0f || Data.PictureSize.Y < 1.0f)
    {
        return;
    }
    const TFunction<void()> Look = MoveTemp(Data.WaitingLook);
    Data.WaitingLook.Reset();
    Look();
}

void FViewportNavigation::SetPlaneView(FViewportData& Data, MEditor& Editor)
{
    const MEntity SceneSettings = Editor.GetScene().GetSettings();
    const bool bSide = SceneSettings.IsValid() && SceneSettings.Get<FSceneSettingsComponent>().Plane == EScenePlane::Side;
    Data.View.SwitchView(bSide ? EEditorView::Front : EEditorView::Top, Data.PictureSize);
}

void FViewportNavigation::FocusSelection(FViewportData& Data, MEditor& Editor, bool bSmooth)
{
    // The sizes of the picture and of the meshes decide how near the view goes, so the focus waits for the first frame and for the selected meshes to load
    FVector Min;
    FVector Max;
    bool bLoading = false;
    const TArray<MEntity> Selected = Editor.GetSelectedEntities();
    const bool bFound = FViewportScene::GetBounds(Editor, Selected, Min, Max, bLoading);
    if (Data.PictureSize.X < 1.0f || Data.PictureSize.Y < 1.0f || bLoading)
    {
        Data.WaitingLook = [&Data, &Editor, bSmooth]()
        { FocusSelection(Data, Editor, bSmooth); };
        return;
    }
    if (bFound)
    {
        Data.View.Frame(Min, Max, Data.PictureSize, bSmooth);
    }
}

TResult<FCommandResult> FViewportNavigation::GoToBookmark(FViewportData& Data, MEditor& Editor, int32 Slot)
{
    const MSceneDocument& Document = Editor.GetScene();
    const TOptional<FEditorViewPose> Saved = FViewBookmarks::Find(Data.BookmarkSetting.Get(), Document.GetReference(), Slot);
    if (!Saved.IsSet())
    {
        return MakeError("{} has no bookmark {}: Ctrl Shift {} keeps one.", Document.GetName(), Slot, Slot);
    }
    StopPiloting(Data);
    Data.View.MoveTo(Saved.GetValue());
    return FCommandResult{};
}

void FViewportNavigation::Pilot(FViewportData& Data, MEditor& Editor, MEntity Camera)
{
    const FCameraComponent* const Lens = Camera.IsValid() ? Camera.Find<FCameraComponent>() : nullptr;
    const FTransformComponent* const Transform = Camera.IsValid() ? Camera.Find<FTransformComponent>() : nullptr;
    if (Lens == nullptr || Transform == nullptr || Editor.IsPlaying())
    {
        return;
    }
    Data.Piloted = Camera.GetId();

    // A perspective camera: the view looks from its eye, through the same lens
    const FTransform& Placed = Transform->World;
    if (Lens->Projection == ECameraProjection::Perspective)
    {
        Data.View.LookFrom(Placed.Location, Placed.Rotation.RotateVector(FVector::Forward()));
        Data.View.SetFieldOfView(Lens->FieldOfView);
        Data.PilotPose = Data.View.GetPose();
        return;
    }

    // A camera of the 2D plane looks down it: the view looks at the plane, with the camera's size on the picture's shorter side once the picture has a size
    if (!Data.View.GetPose().IsOrthographic())
    {
        SetPlaneView(Data, Editor);
    }
    FEditorViewPose Pose = Data.View.GetPose();
    Pose.Target = Placed.Location;
    const float Shorter = FMath::Min(Data.PictureSize.X, Data.PictureSize.Y);
    if (Shorter >= 1.0f)
    {
        Pose.PixelsPerCentimeter = Shorter / FMath::Max(Lens->ViewSize, 1.0f);
    }
    else
    {
        const FEntityId Id = Camera.GetId();
        Data.WaitingLook = [&Data, &Editor, Id]()
        {
            if (Data.Piloted == Id)
            {
                Pilot(Data, Editor, Editor.GetShownWorld().FindById(Id));
            }
        };
    }
    Data.View.MoveTo(Pose);
    Data.PilotPose = Data.View.GetPose();
}

void FViewportNavigation::StopPiloting(FViewportData& Data)
{
    Data.Piloted = FEntityId();
    Data.View.SetFieldOfView(MEditorViewCamera::DefaultFieldOfView);
}

TArray<FNavigationBall> FViewportNavigation::GetNavigation(const FViewportData& Data)
{
    struct FBall
    {
        FVector Axis;
        int32 Color;
        bool bPositive;
        EEditorView View;
        FStringView Label;
    };
    static constexpr FBall Balls[] = {
        {{1.0f, 0.0f, 0.0f}, 0, true, EEditorView::Back, "X"},
        {{0.0f, 1.0f, 0.0f}, 1, true, EEditorView::Right, "Y"},
        {{0.0f, 0.0f, 1.0f}, 2, true, EEditorView::Top, "Z"},
        {{-1.0f, 0.0f, 0.0f}, 0, false, EEditorView::Front, ""},
        {{0.0f, -1.0f, 0.0f}, 1, false, EEditorView::Left, ""},
        {{0.0f, 0.0f, -1.0f}, 2, false, EEditorView::Bottom, ""},
    };
    const FVector Right = Data.View.GetPose().GetRight();
    const FVector Up = Data.View.GetPose().GetUp();
    const FVector Forward = Data.View.GetPose().GetForward();
    TArray<const FBall*> Order;
    for (const FBall& Ball : Balls)
    {
        Order.Add(&Ball);
    }

    // The far balls first, so the near ones cover them
    Order.Sort([&Forward](const FBall* Left, const FBall* RightBall) { return FVector::DotProduct(Left->Axis, Forward) > FVector::DotProduct(RightBall->Axis, Forward); });
    TArray<FNavigationBall> Result;
    for (const FBall* Ball : Order)
    {
        Result.Add({.Offset = FVector2{FVector::DotProduct(Ball->Axis, Right), -FVector::DotProduct(Ball->Axis, Up)}, .Color = Ball->Color, .bPositive = Ball->bPositive, .Label = FString(Ball->Label), .View = Ball->View});
    }
    return Result;
}

FString FViewportNavigation::GetViewLabel(const FViewportData& Data)
{
    return FString::Format("{}{}  {}", MEditorViewCamera::GetName(Data.View.GetPose().View), Data.View.GetPose().IsOrthographic() ? " \xC2\xB7 Ortho" : "", SUI::IconText(EUIIcon::ChevronDown));
}

FString FViewportNavigation::GetMoveHint(const FViewportData& Data)
{
    if (Data.View.GetPose().IsOrthographic())
    {
        return FString("drag: pan \xC2\xB7 wheel: zoom");
    }
    if (Data.bFlying)
    {
        return FString::Format("WASD QE: fly \xC2\xB7 {:.1f} m/s \xC2\xB7 wheel: speed", Data.FlySpeed / 100.0f);
    }
    return FString("right drag + WASD: fly \xC2\xB7 Alt drag: orbit \xC2\xB7 wheel: zoom");
}
