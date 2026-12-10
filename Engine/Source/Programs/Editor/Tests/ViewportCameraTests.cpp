#include "Math/FMatrix44.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/MEditorViewCamera.h"

#include "ViewportTests.h"

#include <doctest/doctest.h>

TEST_CASE("The view camera's rotation turns X, Y and Z into its forward, right and up, in every view")
{
    for (const EEditorView View : {EEditorView::Perspective, EEditorView::Top, EEditorView::Bottom, EEditorView::Front,
             EEditorView::Back, EEditorView::Right, EEditorView::Left})
    {
        MEditorViewCamera Camera;
        Camera.MoveTo({.View = View, .Yaw = 25.0f, .Pitch = 40.0f});
        const FQuat Rotation = Camera.GetPose().GetRotation();
        CHECK(Rotation.RotateVector(FVector::Forward()).Equals(Camera.GetPose().GetForward(), 0.01f));
        CHECK(Rotation.RotateVector(FVector::Right()).Equals(Camera.GetPose().GetRight(), 0.01f));
        CHECK(Rotation.RotateVector(FVector::Up()).Equals(Camera.GetPose().GetUp(), 0.01f));
    }
}

TEST_CASE("A point projects to the same pixel through the overlay's camera as through the renderer's matrices, with "
          "the view's own lens and a piloted camera's")
{
    for (const float FieldOfView : {MEditorViewCamera::DefaultFieldOfView, 30.0f})
    {
        MEditorViewCamera Camera;
        Camera.MoveTo({.View = EEditorView::Perspective,
            .Target = {300.0f, -200.0f, 50.0f},
            .Yaw = -35.0f,
            .Pitch = 30.0f,
            .Distance = 2500.0f});
        Camera.SetFieldOfView(FieldOfView);
        CHECK(Camera.GetFieldOfView() == doctest::Approx(FieldOfView));
        const FVector Eye = Camera.GetPose().GetEye();
        const FMatrix44 ViewProjection = FMatrix44::Perspective(FMath::DegreesToRadians(Camera.GetFieldOfView()),
                                             TestPicture.X / TestPicture.Y, 5.0f)
            * FMatrix44::View(FVector::Zero(), Camera.GetPose().GetRotation());
        for (const FVector& Point : {FVector{0.0f, 0.0f, 0.0f}, FVector{400.0f, 120.0f, 80.0f}, FVector{-150.0f, -600.0f, 10.0f}})
        {
            const TStaticArray<float, 4> Clip = ViewProjection.TransformPointToClip(Point - Eye);
            REQUIRE(Clip[3] > 0.0f);
            const FVector2 Expected{(Clip[0] / Clip[3] * 0.5f + 0.5f) * TestPicture.X, (Clip[1] / Clip[3] * 0.5f + 0.5f) * TestPicture.Y};
            const FVector2 Projected = Camera.Project(Point, TestPicture).Screen;
            CHECK(Projected.X == doctest::Approx(Expected.X).epsilon(0.001));
            CHECK(Projected.Y == doctest::Approx(Expected.Y).epsilon(0.001));
        }
    }
}

TEST_CASE("Looking around keeps the eye where it is, and orbiting around the point looked at keeps it")
{
    MEditorViewCamera Camera;
    Camera.MoveTo({.View = EEditorView::Perspective, .Target = {100.0f, 200.0f, 0.0f}});
    const FVector Eye = Camera.GetPose().GetEye();
    Camera.Look({40.0f, -25.0f});
    CHECK(Camera.GetPose().GetEye().Equals(Eye, 0.1f));
    CHECK(Camera.GetPose().Yaw != -35.0f);

    const FVector Target = Camera.GetPose().Target;
    const float Distance = Camera.GetPose().Distance;
    Camera.Orbit({60.0f, 30.0f}, Target);
    CHECK(Camera.GetPose().Target.Equals(Target, 0.1f));
    CHECK(Camera.GetPose().Distance == doctest::Approx(Distance).epsilon(0.001));
    CHECK((Camera.GetPose().GetEye() - Camera.GetPose().Target).Length() == doctest::Approx(Camera.GetPose().Distance).epsilon(0.001));
}

TEST_CASE("Flying moves the eye and the point looked at together, along the view and the world's up")
{
    MEditorViewCamera Camera;
    Camera.MoveTo({.View = EEditorView::Perspective});
    const FVector Eye = Camera.GetPose().GetEye();
    const FVector Forward = Camera.GetPose().GetForward();

    // Forward is along the view
    Camera.Fly({250.0f, 0.0f, 0.0f});
    CHECK(Camera.GetPose().GetEye().Equals(Eye + Forward * 250.0f, 0.1f));

    // Up is the world's up, whichever way the view looks
    const FVector Before = Camera.GetPose().GetEye();
    Camera.Fly({0.0f, 0.0f, 500.0f});
    CHECK(Camera.GetPose().GetEye().Equals(Before + FVector{0.0f, 0.0f, 500.0f}, 0.1f));
}

TEST_CASE("The wheel makes flying faster by a quarter a step, within its limits")
{
    FViewportData Data;
    Data.FlySpeed = 500.0f;
    FViewportNavigation::ChangeFlySpeed(Data, 1.0f);
    CHECK(Data.FlySpeed == doctest::Approx(625.0f));
    FViewportNavigation::ChangeFlySpeed(Data, -1.0f);
    CHECK(Data.FlySpeed == doctest::Approx(500.0f));
    FViewportNavigation::ChangeFlySpeed(Data, 100.0f);
    CHECK(Data.FlySpeed == doctest::Approx(200000.0f));
    FViewportNavigation::ChangeFlySpeed(Data, -200.0f);
    CHECK(Data.FlySpeed == doctest::Approx(10.0f));
}

TEST_CASE("Only a speed the wheel changed is marked for saving, and a speed read at start is clamped")
{
    FViewportData Data;
    Data.FlySpeed = FViewportNavigation::ClampFlySpeed(5.0f);
    CHECK(Data.FlySpeed == doctest::Approx(10.0f));
    CHECK_FALSE(Data.bFlySpeedChanged);
    FViewportNavigation::ChangeFlySpeed(Data, -1.0f);
    CHECK_FALSE(Data.bFlySpeedChanged);
    FViewportNavigation::ChangeFlySpeed(Data, 1.0f);
    CHECK(Data.bFlySpeedChanged);
}

TEST_CASE("The viewport holds the mouse only while flying, orbiting or panning in perspective")
{
    FViewportData Data;
    Data.GetPane().View.SwitchView(EEditorView::Perspective, TestPicture);
    CHECK_FALSE(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingLeft = true}));
    CHECK(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingMiddle = true}));
    Data.bFlying = true;
    CHECK(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingRight = true}));
    Data.bFlying = false;
    Data.bOrbiting = true;
    CHECK(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingLeft = true, .bAlt = true}));
    Data.bOrbiting = false;

    // A flat view pans with the cursor in sight, so the world stays under it
    Data.GetPane().View.SwitchView(EEditorView::Top, TestPicture);
    CHECK_FALSE(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingMiddle = true}));
    CHECK_FALSE(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingRight = true}));
}

TEST_CASE("Piloting stopped from another pane gives the pane that piloted its own lens back")
{
    FViewportData Data;
    Data.Panes.Add({});
    Data.PilotPane = 0;
    Data.GetPane().View.SetFieldOfView(30.0f);
    FViewport::SelectPane(Data, 1);
    FViewportEdits::StopPiloting(Data);
    FViewport::SelectPane(Data, 0);
    CHECK(Data.GetPane().View.GetFieldOfView() == doctest::Approx(MEditorViewCamera::DefaultFieldOfView));
}

TEST_CASE("Framing a box puts all its corners inside the picture, in perspective and without")
{
    const FVector Min{-300.0f, 100.0f, 0.0f};
    const FVector Max{500.0f, 400.0f, 250.0f};
    for (const EEditorView View : {EEditorView::Perspective, EEditorView::Top, EEditorView::Front})
    {
        MEditorViewCamera Camera;
        Camera.MoveTo({.View = View});
        Camera.Frame(Min, Max, TestPicture, false);
        CHECK_FALSE(Camera.IsMoving());
        CHECK(Camera.GetPose().Target.Equals((Min + Max) * 0.5f, 0.01f));
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            const FVector Point{(Corner & 1) != 0 ? Max.X : Min.X, (Corner & 2) != 0 ? Max.Y : Min.Y, (Corner & 4) != 0 ? Max.Z : Min.Z};
            const FCameraPoint Projected = Camera.Project(Point, TestPicture);
            CHECK(Projected.Depth > 0.0f);
            CHECK(Projected.Screen.X >= 0.0f);
            CHECK(Projected.Screen.X <= TestPicture.X);
            CHECK(Projected.Screen.Y >= 0.0f);
            CHECK(Projected.Screen.Y <= TestPicture.Y);
        }
    }
}

TEST_CASE("Framing a tiny thing keeps a few meters of the world around it in a flat view, and goes near it in perspective")
{
    const FVector Point{120.0f, -40.0f, 0.0f};
    MEditorViewCamera Flat;
    Flat.Frame(Point, Point, TestPicture, false);
    const FVector Edge = Flat.Unproject({0.0f, TestPicture.Y * 0.5f}, TestPicture);
    CHECK((Edge - Point).Length() >= 300.0f);
    MEditorViewCamera Perspective;
    Perspective.MoveTo({.View = EEditorView::Perspective});
    Perspective.Frame(Point, Point, TestPicture, false);
    CHECK(Perspective.GetPose().Distance < 300.0f);
}

TEST_CASE("Switching between perspective and a flat view keeps how large the point looked at shows")
{
    MEditorViewCamera Camera;
    Camera.MoveTo({.View = EEditorView::Top, .PixelsPerCentimeter = 0.5f});
    Camera.SwitchView(EEditorView::Perspective, TestPicture);

    // A centimeter at the target covers half a pixel: the distance is the focal length in pixels over 0.5
    const float FocalPerHeight = 0.5f / FMath::Tan(FMath::DegreesToRadians(Camera.GetFieldOfView()) * 0.5f);
    CHECK(Camera.GetPose().Distance == doctest::Approx(FocalPerHeight * TestPicture.Y / 0.5f));
    Camera.SwitchView(EEditorView::Front, TestPicture);
    CHECK(Camera.GetPose().PixelsPerCentimeter == doctest::Approx(0.5f));
}

TEST_CASE("Looking from a camera's place puts the eye there and looks the way it faces")
{
    MEditorViewCamera View;
    const FVector Eye{-2600.0f, -1800.0f, 420.0f};
    const FVector Forward = FVector{0.8f, 0.5f, -0.2f}.GetSafeNormal();
    View.LookFrom(Eye, Forward);
    CHECK_FALSE(View.GetPose().IsOrthographic());
    CHECK(View.GetPose().GetEye().Equals(Eye, 0.5f));
    CHECK(View.GetPose().GetForward().Equals(Forward, 0.0001f));
}

TEST_CASE("A camera placed where a pose looks from, turned as it is, gives the same view when looked through")
{
    for (const FEditorViewPose& Pose : {FEditorViewPose{.View = EEditorView::Perspective},
             FEditorViewPose{.View = EEditorView::Perspective,
                 .Target = {300.0f, -900.0f, 80.0f},
                 .Yaw = 140.0f,
                 .Pitch = -20.0f,
                 .Distance = 1200.0f}})
    {
        MEditorViewCamera View;
        View.LookFrom(Pose.GetEye(), Pose.GetRotation().RotateVector(FVector::Forward()));
        CHECK(View.GetPose().GetEye().Equals(Pose.GetEye(), 0.5f));
        CHECK(View.GetPose().GetForward().Equals(Pose.GetForward(), 0.0001f));
        CHECK(View.GetPose().GetRight().Equals(Pose.GetRight(), 0.0001f));
    }
}

TEST_CASE("A pose given to the view camera is kept inside its limits")
{
    MEditorViewCamera Camera;
    Camera.MoveTo({.View = EEditorView::Perspective, .PixelsPerCentimeter = 1000.0f, .Pitch = 120.0f, .Distance = 1.0f});
    CHECK(Camera.GetPose().Pitch == doctest::Approx(89.0f));
    CHECK(Camera.GetPose().Distance == doctest::Approx(50.0f));
    CHECK(Camera.GetPose().PixelsPerCentimeter == doctest::Approx(20.0f));
}

TEST_CASE("Orbiting around a point off the middle keeps it on the same pixel and at the same distance from the eye")
{
    MEditorViewCamera Camera;
    Camera.MoveTo({.View = EEditorView::Perspective, .Target = {100.0f, 200.0f, 0.0f}, .Yaw = -35.0f, .Pitch = 30.0f, .Distance = 3000.0f});
    const FVector Pivot{600.0f, -300.0f, 150.0f};
    const FVector2 Before = Camera.Project(Pivot, TestPicture).Screen;
    const float Range = (Pivot - Camera.GetPose().GetEye()).Length();
    const FVector Eye = Camera.GetPose().GetEye();
    Camera.Orbit({60.0f, 25.0f}, Pivot);

    // The eye moved around the pivot, which stays where it was on the picture
    CHECK_FALSE(Camera.GetPose().GetEye().Equals(Eye, 1.0f));
    const FVector2 After = Camera.Project(Pivot, TestPicture).Screen;
    CHECK(After.X == doctest::Approx(Before.X).epsilon(0.0001));
    CHECK(After.Y == doctest::Approx(Before.Y).epsilon(0.0001));
    CHECK((Pivot - Camera.GetPose().GetEye()).Length() == doctest::Approx(Range).epsilon(0.0001));

    // The view now looks at the pivot's depth, so the wheel moves toward it
    CHECK(Camera.GetPose().Distance
        == doctest::Approx(FVector::DotProduct(Pivot - Camera.GetPose().GetEye(), Camera.GetPose().GetForward()))
            .epsilon(0.0001));
}

TEST_CASE("A smooth frame approaches its goal, ends exactly where an instant frame does, reports the goal as its final "
          "pose, and stops where it is when the view is turned")
{
    const FVector Min{-300.0f, 100.0f, 0.0f};
    const FVector Max{500.0f, 400.0f, 250.0f};
    const FEditorViewPose Start{.View = EEditorView::Perspective, .Target = {4000.0f, -2000.0f, 0.0f}, .Distance = 9000.0f};
    MEditorViewCamera Instant;
    Instant.MoveTo(Start);
    Instant.Frame(Min, Max, TestPicture, false);
    MEditorViewCamera Smooth;
    Smooth.MoveTo(Start);
    Smooth.Frame(Min, Max, TestPicture, true);

    // It starts where it was, and already knows where it ends
    CHECK(Smooth.IsMoving());
    CHECK(Smooth.GetPose() == Start);
    CHECK(Smooth.GetFinalPose() == Instant.GetPose());

    // Each step closes in, and the last lands exactly on the goal
    float Left = (Smooth.GetPose().Target - Instant.GetPose().Target).Length();
    Smooth.Advance(1.0f / 60.0f);
    CHECK((Smooth.GetPose().Target - Instant.GetPose().Target).Length() < Left);
    for (int32 Frame = 0; Frame < 600 && Smooth.IsMoving(); ++Frame)
    {
        Left = (Smooth.GetPose().Target - Instant.GetPose().Target).Length();
        Smooth.Advance(1.0f / 60.0f);
        CHECK((Smooth.GetPose().Target - Instant.GetPose().Target).Length() <= Left);
    }
    CHECK_FALSE(Smooth.IsMoving());
    CHECK(Smooth.GetPose() == Instant.GetPose());

    // Turning the view while it moves stops the move where the view is
    MEditorViewCamera Turned;
    Turned.MoveTo(Start);
    Turned.Frame(Min, Max, TestPicture, true);
    Turned.Advance(1.0f / 60.0f);
    Turned.Look({10.0f, 0.0f});
    CHECK_FALSE(Turned.IsMoving());
    CHECK(Turned.GetFinalPose() == Turned.GetPose());
    CHECK_FALSE(Turned.GetPose().Target.Equals(Instant.GetPose().Target, 1.0f));
}

TEST_CASE("A view along an axis turned into perspective looks the same way and keeps how large the target shows")
{
    for (const EEditorView View : {EEditorView::Top, EEditorView::Bottom, EEditorView::Front, EEditorView::Back,
             EEditorView::Right, EEditorView::Left})
    {
        CAPTURE(MEditorViewCamera::GetName(View));
        MEditorViewCamera Camera;
        Camera.MoveTo({.View = View, .Target = {100.0f, 200.0f, 0.0f}, .PixelsPerCentimeter = 0.5f});
        const FEditorViewPose Flat = Camera.GetPose();
        const FVector Near = Flat.Target + Flat.GetRight() * 30.0f + Flat.GetUp() * 20.0f;
        const FVector2 Before = Camera.Project(Near, TestPicture).Screen;
        Camera.TurnToPerspective(TestPicture);
        const FEditorViewPose& Turned = Camera.GetPose();
        CHECK(FVector::DotProduct(Turned.GetForward(), Flat.GetForward()) > 0.999f);
        CHECK(Turned.GetRight().Equals(Flat.GetRight(), 0.001f));
        CHECK(Turned.Target.Equals(Flat.Target, 0.001f));
        const float FocalPerHeight = 0.5f / FMath::Tan(FMath::DegreesToRadians(Camera.GetFieldOfView()) * 0.5f);
        CHECK(Turned.Distance == doctest::Approx(FocalPerHeight * TestPicture.Y / 0.5f));

        // A point beside the target shows at the same pixel, give or take the perspective at its edge
        CHECK((Camera.Project(Near, TestPicture).Screen - Before).Length() <= 1.0f);
    }
}

TEST_CASE("Perspective comes back at its last angle; only an orbit's turn looks the way the flat view did")
{
    MEditorViewCamera Camera;
    Camera.MoveTo({.View = EEditorView::Perspective, .Yaw = 30.0f, .Pitch = -25.0f});
    Camera.SwitchView(EEditorView::Top, TestPicture);
    Camera.SwitchView(EEditorView::Perspective, TestPicture);
    CHECK(Camera.GetPose().Yaw == doctest::Approx(30.0f));
    CHECK(Camera.GetPose().Pitch == doctest::Approx(-25.0f));
    Camera.ShowPlane(EEditorView::Front, TestPicture);
    Camera.SwitchView(EEditorView::Perspective, TestPicture);
    CHECK(Camera.GetPose().Yaw == doctest::Approx(30.0f));
    CHECK(Camera.GetPose().Pitch == doctest::Approx(-25.0f));
    Camera.SwitchView(EEditorView::Top, TestPicture);
    Camera.TurnToPerspective(TestPicture);
    CHECK(Camera.GetPose().Pitch > 80.0f);
}

TEST_CASE("The 2D plane is a marked flat view that any other view leaves")
{
    MEditorViewCamera Camera;
    Camera.ShowPlane(EEditorView::Front, TestPicture);
    CHECK(Camera.GetPose().View == EEditorView::Front);
    CHECK(Camera.GetPose().bPlane);
    Camera.SwitchView(EEditorView::Front, TestPicture);
    CHECK_FALSE(Camera.GetPose().bPlane);

    // Looking from a camera, or a pose moved to perspective, is never the plane
    Camera.ShowPlane(EEditorView::Top, TestPicture);
    Camera.LookFrom({0.0f, 0.0f, 500.0f}, {1.0f, 0.0f, -0.5f});
    CHECK_FALSE(Camera.GetPose().bPlane);
    Camera.ShowPlane(EEditorView::Top, TestPicture);
    FEditorViewPose Pose = Camera.GetPose();
    Pose.View = EEditorView::Perspective;
    Camera.MoveTo(Pose);
    CHECK_FALSE(Camera.GetPose().bPlane);
}

TEST_CASE("The navigation disc rings the current view's ball, which picks the opposite side")
{
    FViewportData Data;
    Data.GetPane().View.SwitchView(EEditorView::Top, TestPicture);
    int32 Ringed = 0;
    for (const FNavigationBall& Ball : FViewportNavigation::GetNavigation(Data))
    {
        Ringed += Ball.bCurrent ? 1 : 0;
        if (Ball.Label == "Z")
        {
            CHECK(Ball.bCurrent);
            CHECK(Ball.View == EEditorView::Bottom);
        }
        if (Ball.Label == "X")
        {
            CHECK(Ball.View == EEditorView::Back);
        }
    }
    CHECK(Ringed == 1);
    CHECK(MEditorViewCamera::GetShortcut(EEditorView::Back) == "Ctrl 1");

    // Perspective and the 2D plane ring no ball
    Data.GetPane().View.SwitchView(EEditorView::Perspective, TestPicture);
    for (const FNavigationBall& Ball : FViewportNavigation::GetNavigation(Data))
    {
        CHECK_FALSE(Ball.bCurrent);
    }
    Data.GetPane().View.ShowPlane(EEditorView::Top, TestPicture);
    for (const FNavigationBall& Ball : FViewportNavigation::GetNavigation(Data))
    {
        CHECK_FALSE(Ball.bCurrent);
    }
    CHECK(FViewportNavigation::GetViewLabel(Data).StartsWith("2D Plane"));
}

TEST_CASE("The move keys follow the view: fly in perspective, pan along an axis and on the 2D plane")
{
    FViewportData Data;
    Data.GetPane().View.SwitchView(EEditorView::Perspective, TestPicture);
    CHECK(FViewportNavigation::GetMoveKeys(Data).StartsWith("Right-drag + WASD: fly"));
    Data.GetPane().View.SwitchView(EEditorView::Top, TestPicture);
    CHECK(FViewportNavigation::GetMoveKeys(Data).StartsWith("Right-drag: pan"));
    Data.GetPane().View.ShowPlane(EEditorView::Top, TestPicture);
    CHECK(FViewportNavigation::GetMoveKeys(Data).Contains("Alt-drag: pan"));
}

TEST_CASE("A held navigation disc lets go when another pane takes the mouse")
{
    FViewportData Data;
    FViewportNavigation::PressDisc(Data, EEditorView::Right);
    FViewport::ActivatePane(Data, 0);
    CHECK(Data.bDiscHeld);
    FViewport::ActivatePane(Data, 1);
    CHECK_FALSE(Data.bDiscHeld);
    CHECK_FALSE(Data.DiscBall.IsSet());
}

TEST_CASE("A click on a disc ball looks along its axis; a drag on the disc orbits in perspective")
{
    FViewportData Data;
    Data.GetPane().PictureSize = TestPicture;
    Data.GetPane().View.SwitchView(EEditorView::Perspective, TestPicture);

    // A press and a release with no move between them
    FViewportNavigation::PressDisc(Data, EEditorView::Right);
    FViewportNavigation::DragDisc(Data, {.bClicked = true, .bDraggingLeft = true});
    FViewportNavigation::DragDisc(Data, {});
    CHECK_FALSE(Data.bDiscHeld);
    CHECK(Data.GetPane().View.GetPose().View == EEditorView::Right);

    // A drag from a ball turns the flat view into perspective and orbits it; letting go picks no view
    const FVector Facing = Data.GetPane().View.GetPose().GetForward();
    FViewportNavigation::PressDisc(Data, EEditorView::Top);
    FViewportNavigation::DragDisc(Data, {.Delta = {1.0f, 0.0f}, .bDraggingLeft = true});
    CHECK(Data.GetPane().View.GetPose().View == EEditorView::Right);
    FViewportNavigation::DragDisc(Data, {.Delta = {20.0f, 0.0f}, .bDraggingLeft = true});
    CHECK(Data.bOrbiting);
    CHECK_FALSE(Data.GetPane().View.GetPose().IsOrthographic());
    CHECK(FVector::DotProduct(Data.GetPane().View.GetPose().GetForward(), Facing) < 0.999f);
    FViewportNavigation::DragDisc(Data, {});
    CHECK_FALSE(Data.bOrbiting);
    CHECK(Data.GetPane().View.GetPose().View == EEditorView::Perspective);

    // A press on the face let go without a drag changes nothing
    const FEditorViewPose Kept = Data.GetPane().View.GetPose();
    FViewportNavigation::PressDisc(Data, {});
    FViewportNavigation::DragDisc(Data, {.Delta = {1.0f, 0.0f}, .bClicked = true, .bDraggingLeft = true});
    FViewportNavigation::DragDisc(Data, {});
    CHECK_FALSE(Data.bDiscHeld);
    CHECK(Data.GetPane().View.GetPose() == Kept);

    // The 2D plane never turns
    Data.GetPane().View.ShowPlane(EEditorView::Top, TestPicture);
    FViewportNavigation::PressDisc(Data, {});
    FViewportNavigation::DragDisc(Data, {.Delta = {30.0f, 10.0f}, .bDraggingLeft = true});
    FViewportNavigation::DragDisc(Data, {});
    CHECK(Data.GetPane().View.GetPose().bPlane);
    CHECK(Data.GetPane().View.GetPose().View == EEditorView::Top);
}
