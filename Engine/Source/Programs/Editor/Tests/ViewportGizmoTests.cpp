#include "Math/Library/FMath.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "ViewportTests.h"

#include <doctest/doctest.h>

TEST_CASE("Dragging along a gizmo axis measures the distance along that axis under the mouse")
{
    // From above, a centimeter is a pixel
    MEditorViewCamera View;
    View.MoveTo({.View = EEditorView::Top, .PixelsPerCentimeter = 1.0f});
    const FCameraView Camera = View.GetCameraView();
    const FVector2 Middle = TestPicture * 0.5f;
    const FVector2 AlongX = Camera.Project({1.0f, 0.0f, 0.0f}, TestPicture).Screen - Middle;
    const FVector2 AlongY = Camera.Project({0.0f, 1.0f, 0.0f}, TestPicture).Screen - Middle;
    const float Start = FViewportGizmo::GetAxisDistance(Camera, TestPicture, FVector::Zero(), FVector::Forward(), Middle);
    CHECK(Start == doctest::Approx(0.0f).epsilon(0.001));
    CHECK(FViewportGizmo::GetAxisDistance(
              Camera, TestPicture, FVector::Zero(), FVector::Forward(), Middle + AlongX * 40.0f)
        == doctest::Approx(40.0f).epsilon(0.001));

    // Moving across the axis moves nothing along it
    CHECK(FViewportGizmo::GetAxisDistance(
              Camera, TestPicture, FVector::Zero(), FVector::Forward(), Middle + AlongY * 70.0f)
        == doctest::Approx(0.0f).epsilon(0.001));

    // In perspective, the point under the mouse at the end of the drag lies on the axis
    MEditorViewCamera Perspective;
    Perspective.MoveTo({.View = EEditorView::Perspective});
    const FCameraView Angled = Perspective.GetCameraView();
    const FVector Origin{0.0f, 0.0f, 0.0f};
    const FVector2 Pixel = Angled.Project({250.0f, 0.0f, 0.0f}, TestPicture).Screen;
    CHECK(FViewportGizmo::GetAxisDistance(Angled, TestPicture, Origin, FVector::Forward(), Pixel)
        == doctest::Approx(250.0f).epsilon(0.001));
}

TEST_CASE("Dragging a gizmo square follows the mouse across its plane, and a ring turns the right way")
{
    MEditorViewCamera Perspective;
    Perspective.MoveTo({.View = EEditorView::Perspective});
    const FCameraView Camera = Perspective.GetCameraView();
    const FVector Point{120.0f, -80.0f, 0.0f};
    const TOptional<FVector> OnPlane = FViewportGizmo::GetPlanePoint(
        Camera, TestPicture, FVector::Zero(), FVector::Up(), Camera.Project(Point, TestPicture).Screen);
    REQUIRE(OnPlane.IsSet());
    CHECK(OnPlane.GetValue().Equals(Point, 0.1f));

    // A drag from +X to +Y around +Z is a quarter turn the positive way
    const FVector2 From = Camera.Project({100.0f, 0.0f, 0.0f}, TestPicture).Screen;
    const FVector2 To = Camera.Project({0.0f, 100.0f, 0.0f}, TestPicture).Screen;
    CHECK(FViewportGizmo::GetRingAngle(Camera, TestPicture, FVector::Zero(), FVector::Up(), From, To)
        == doctest::Approx(FMath::Pi * 0.5f).epsilon(0.001));
    CHECK(FViewportGizmo::GetRingAngle(Camera, TestPicture, FVector::Zero(), FVector::Up(), To, From)
        == doctest::Approx(-FMath::Pi * 0.5f).epsilon(0.001));

    // From above, the same drag turns the same way
    MEditorViewCamera Top;
    Top.MoveTo({.View = EEditorView::Top, .PixelsPerCentimeter = 1.0f});
    const FCameraView Flat = Top.GetCameraView();
    CHECK(FViewportGizmo::GetRingAngle(Flat, TestPicture, FVector::Zero(), FVector::Up(),
              Flat.Project({100.0f, 0.0f, 0.0f}, TestPicture).Screen,
              Flat.Project({0.0f, 100.0f, 0.0f}, TestPicture).Screen)
        == doctest::Approx(FMath::Pi * 0.5f).epsilon(0.001));
}

TEST_CASE("The gizmo's shapes are found under the mouse, and from above only the handles that show are")
{
    MEditorViewCamera Top;
    Top.MoveTo({.View = EEditorView::Top, .PixelsPerCentimeter = 1.0f});
    const FCameraView Camera = Top.GetCameraView();
    const FGizmoFrame Frame = FViewportGizmo::MakeFrame(Camera, TestPicture, FTransform(), EGizmoSpace::World, EViewportTool::Move, 72.0f);
    CHECK(Frame.Length == doctest::Approx(72.0f));
    const TArray<FGizmoShape> Shapes = FViewportGizmo::BuildShapes(Frame, EViewportTool::Move, Camera, TestPicture, 1.0f, EGizmoPart::None);
    const FVector2 Middle = TestPicture * 0.5f;
    const FVector2 AlongX = Camera.Project({1.0f, 0.0f, 0.0f}, TestPicture).Screen - Middle;
    const FVector2 AlongY = Camera.Project({0.0f, 1.0f, 0.0f}, TestPicture).Screen - Middle;
    CHECK(FViewportGizmo::HitTest(Shapes, Middle, 7.0f) == EGizmoPart::Center);
    CHECK(FViewportGizmo::HitTest(Shapes, Middle + AlongX * 60.0f, 7.0f) == EGizmoPart::AxisX);
    CHECK(FViewportGizmo::HitTest(Shapes, Middle + AlongY * 60.0f, 7.0f) == EGizmoPart::AxisY);
    CHECK(FViewportGizmo::HitTest(Shapes, Middle + (AlongX + AlongY) * 24.0f, 7.0f) == EGizmoPart::PlaneXY);
    CHECK(FViewportGizmo::HitTest(Shapes, Middle + (AlongX + AlongY) * 200.0f, 7.0f) == EGizmoPart::None);

    // Z points at the eye, so its arrow and the squares seen edge-on are not there to take
    for (const FGizmoShape& Shape : Shapes)
    {
        CHECK(Shape.Part != EGizmoPart::AxisZ);
        CHECK(Shape.Part != EGizmoPart::PlaneYZ);
        CHECK(Shape.Part != EGizmoPart::PlaneXZ);
    }

    // From above, only the ring around Z shows
    const TArray<FGizmoShape> Rings =
        FViewportGizmo::BuildShapes(Frame, EViewportTool::Rotate, Camera, TestPicture, 1.0f, EGizmoPart::None);
    REQUIRE_FALSE(Rings.IsEmpty());
    for (const FGizmoShape& Shape : Rings)
    {
        CHECK(Shape.Part == EGizmoPart::RingZ);
    }
}

TEST_CASE("Snapping rounds to the nearest step, and a step of 0 keeps the value")
{
    CHECK(FViewportGizmo::Snap(23.0f, 16.0f) == doctest::Approx(16.0f));
    CHECK(FViewportGizmo::Snap(25.0f, 16.0f) == doctest::Approx(32.0f));
    CHECK(FViewportGizmo::Snap(-8.5f, 16.0f) == doctest::Approx(-16.0f));
    CHECK(FViewportGizmo::Snap(7.3f, 0.0f) == doctest::Approx(7.3f));
    CHECK(FViewportGizmo::GetAxisIndex(EGizmoPart::PlaneXZ) == 1);
    CHECK(FViewportGizmo::GetAxisIndex(EGizmoPart::RingZ) == 2);
    CHECK(FViewportGizmo::GetAxisIndex(EGizmoPart::Center) == -1);
}

TEST_CASE("Unwrapping steps around a ring gives a whole turn, and coming back gives zero")
{
    // The angle measured from the start jumps from +180 to -180 halfway round
    float Degrees = 0.0f;
    for (const float Raw : {45.0f, 120.0f, 175.0f, -170.0f, -90.0f, -10.0f, 0.0f})
    {
        Degrees = FViewportGizmo::Unwrap(Degrees, Raw);
    }
    CHECK(Degrees == doctest::Approx(360.0f));
    for (const float Raw : {-10.0f, -90.0f, -170.0f, 175.0f, 120.0f, 45.0f, 0.0f})
    {
        Degrees = FViewportGizmo::Unwrap(Degrees, Raw);
    }
    CHECK(Degrees == doctest::Approx(0.0f));

    // Past a whole turn it keeps counting
    CHECK(FViewportGizmo::Unwrap(350.0f, 20.0f) == doctest::Approx(380.0f));
}
