#include "Components/Data/Components.h"
#include "Math/FMatrix44.h"
#include "Math/FRotator.h"
#include "Rendering/FCameraView.h"
#include "World/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// Expected values worked out by hand: an 800x600 picture has its center at pixel (400, 300)
TEST_CASE("A view facing a 2D plane maps plane positions to the picture with y flipped")
{
    const FCameraView View = FCameraView::FacingPlane(FScenePlane{}, {1000.0f, 500.0f}, 0.5f);
    const FVector2 Picture{800.0f, 600.0f};
    CHECK(View.GetPlaneCenter().Equals({1000.0f, 500.0f}));
    CHECK(View.PlaneToScreen({1000.0f, 500.0f}, Picture).Equals({400.0f, 300.0f}));

    // 200 cm right and 100 cm up is 100 pixels right and 50 pixels up the picture
    CHECK(View.PlaneToScreen({1200.0f, 600.0f}, Picture).Equals({500.0f, 250.0f}));
    CHECK(View.ScreenToPlane({500.0f, 250.0f}, Picture).Equals({1200.0f, 600.0f}));
    CHECK(View.ScreenToPlane({0.0f, 0.0f}, Picture).Equals({200.0f, 1100.0f}));
    CHECK(View.GetVisiblePlaneSize(Picture).Equals({1600.0f, 1200.0f}));

    // A world point projects where its plane position does
    CHECK(View.Project(FScenePlane{}.FromPlane({1200.0f, 600.0f}), Picture).Screen.Equals({500.0f, 250.0f}));
}

TEST_CASE("A view facing the side plane has world +Y to the right and +Z up")
{
    const FScenePlane Side{.Plane = EScenePlane::Side};
    const FCameraView View = FCameraView::FacingPlane(Side, {0.0f, 0.0f}, 1.0f);
    const FVector2 Picture{800.0f, 600.0f};
    CHECK(View.Project({0.0f, 100.0f, 50.0f}, Picture).Screen.Equals({500.0f, 250.0f}));
    CHECK(View.PlaneToScreen({100.0f, 50.0f}, Picture).Equals({500.0f, 250.0f}));
    CHECK(View.Project({300.0f, 0.0f, 0.0f}, Picture).Depth > 0.0f);
}

TEST_CASE("A perspective view draws farther points nearer the center, and its rays go through the pixels")
{
    const FCameraView View = FCameraView::Perspective({0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}, 1.0f);
    const FVector2 Picture{800.0f, 600.0f};
    const FCameraPoint Near = View.Project({100.0f, 50.0f, 0.0f}, Picture);
    const FCameraPoint Far = View.Project({200.0f, 50.0f, 0.0f}, Picture);
    CHECK(Near.Depth == doctest::Approx(100.0f));
    CHECK(Near.Screen.X == doctest::Approx(400.0f + 600.0f * 0.5f));
    CHECK(Far.Screen.X == doctest::Approx(400.0f + 600.0f * 0.25f));
    CHECK(View.Project({-100.0f, 0.0f, 0.0f}, Picture).Depth < 0.0f);

    const FVector Ray = View.GetRayDirection(Near.Screen, Picture);
    CHECK(Ray.Equals(FVector{100.0f, 50.0f, 0.0f}.GetSafeNormal(), 1.0e-4f));
    CHECK(View.GetRayStart(Near.Screen, Picture).Equals(FVector::Zero()));
}

// Frames for the camera view tests
class FCameraViewTestFrames final
{
public: // Functions
    FCameraViewTestFrames() = delete;

    /** A frame seen through a perspective camera at Eye, turned by Rotation, with a vertical FieldOfView in degrees */
    [[nodiscard]] static FRenderFrame MakePerspective(const FVector& Eye, const FQuat& Rotation, float FieldOfView)
    {
        FRenderFrame Frame;
        Frame.Camera = {.bValid = true, .Center = {}, .ViewSize = 1000.0f};
        Frame.Scene.Eye = Eye;
        Frame.Scene.Rotation = Rotation;
        Frame.Scene.Projection = ECameraProjection::Perspective;
        Frame.Scene.FieldOfView = FieldOfView;
        return Frame;
    }
};

TEST_CASE("A perspective frame's view puts points where the renderer's matrices draw them")
{
    const FVector Eye{100.0f, -50.0f, 300.0f};
    const FQuat Rotation = FRotator{.Pitch = -20.0f, .Yaw = 35.0f, .Roll = 0.0f}.ToQuat();
    const FRenderFrame Frame = FCameraViewTestFrames::MakePerspective(Eye, Rotation, 55.0f);
    for (const FVector2 Picture : {FVector2{800.0f, 600.0f}, FVector2{300.0f, 600.0f}})
    {
        const TOptional<FCameraView> View = FRenderFrames::GetCameraView(Frame, Picture);
        REQUIRE(View.IsSet());
        const FMatrix44 ViewProjection = FMatrix44::Perspective(FMath::DegreesToRadians(55.0f), Picture.X / Picture.Y, 10.0f) * FMatrix44::View(FVector::Zero(), Rotation);
        for (const FVector& Point : {FVector{900.0f, 400.0f, 0.0f}, FVector{700.0f, -200.0f, 150.0f}, FVector{1500.0f, 300.0f, -80.0f}})
        {
            float Clip[4];
            ViewProjection.TransformPoint(Point - Eye, Clip);
            REQUIRE(Clip[3] > 0.0f);
            const FVector2 Expected{(Clip[0] / Clip[3] * 0.5f + 0.5f) * Picture.X, (Clip[1] / Clip[3] * 0.5f + 0.5f) * Picture.Y};
            const FCameraPoint Projected = View->Project(Point, Picture);
            CHECK(Projected.Depth > 0.0f);
            CHECK(Projected.Screen.X == doctest::Approx(Expected.X).epsilon(0.001));
            CHECK(Projected.Screen.Y == doctest::Approx(Expected.Y).epsilon(0.001));
        }
    }
}

// Worked out by hand: a 90 degree field of view on a picture 100 high has a focal length of 50,
// so a point 100 ahead and 50 to the right lands 25 right of the center (100, 50)
TEST_CASE("A perspective frame's view projects a point as worked out by hand")
{
    const TOptional<FCameraView> View = FRenderFrames::GetCameraView(FCameraViewTestFrames::MakePerspective(FVector::Zero(), FQuat::Identity(), 90.0f), {200.0f, 100.0f});
    REQUIRE(View.IsSet());
    const FCameraPoint Point = View->Project({100.0f, 50.0f, 0.0f}, {200.0f, 100.0f});
    CHECK(Point.Screen.X == doctest::Approx(125.0f));
    CHECK(Point.Screen.Y == doctest::Approx(50.0f));
    CHECK(Point.Depth == doctest::Approx(100.0f));
}

// Worked out by hand: a view 100 cm across the shorter side of a 200 by 100 picture draws a
// pixel per centimeter, with its center (10, 20) in the middle of the picture
TEST_CASE("An orthographic frame's view is the flat view its sprites are drawn through")
{
    FRenderFrame Frame;
    Frame.Camera = {.bValid = true, .Center = {10.0f, 20.0f}, .ViewSize = 100.0f};
    Frame.Scene.Projection = ECameraProjection::Orthographic;
    const TOptional<FCameraView> View = FRenderFrames::GetCameraView(Frame, {200.0f, 100.0f});
    REQUIRE(View.IsSet());
    const FCameraView Plane = FRenderFrames::GetPlaneView(Frame, {200.0f, 100.0f});
    CHECK(View->bOrthographic);
    CHECK(View->Location.Equals(Plane.Location));
    CHECK(View->PixelsPerCentimeter == doctest::Approx(1.0f));
    CHECK(View->PlaneToScreen({10.0f, 20.0f}, {200.0f, 100.0f}).Equals({100.0f, 50.0f}));
    CHECK(View->PlaneToScreen({60.0f, 20.0f}, {200.0f, 100.0f}).Equals({150.0f, 50.0f}));
}

TEST_CASE("A frame without a camera has no view")
{
    CHECK_FALSE(FRenderFrames::GetCameraView(FRenderFrame{}, {200.0f, 100.0f}).IsSet());
    TUniquePtr<MWorld> World = MWorld::Create();
    CHECK_FALSE(FRenderFrames::GetCameraView(*World, {200.0f, 100.0f}).IsSet());
}

TEST_CASE("The view of a world is where its camera ended the last step, as a frame drawn at that moment sees it")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MEntity Camera = World->CreateEntity("Camera");
    FTransformComponent& Transform = Camera.Add<FTransformComponent>();
    FCameraComponent& Lens = Camera.Add<FCameraComponent>();
    Lens.Projection = ECameraProjection::Perspective;
    Lens.FieldOfView = 70.0f;
    World->FixedUpdate(1.0f / 60.0f);
    Transform.Local.Location = {500.0f, 0.0f, 100.0f};
    World->FixedUpdate(1.0f / 60.0f);

    const FVector2 Picture{640.0f, 360.0f};
    const TOptional<FCameraView> FromWorld = FRenderFrames::GetCameraView(*World, Picture);
    const TOptional<FCameraView> FromFrame = FRenderFrames::GetCameraView(FRenderFrames::Build(*World, 1.0f, nullptr), Picture);
    const TOptional<FCameraView> Between = FRenderFrames::GetCameraView(FRenderFrames::Build(*World, 0.5f, nullptr), Picture);
    REQUIRE(FromWorld.IsSet());
    REQUIRE(FromFrame.IsSet());
    REQUIRE(Between.IsSet());
    CHECK(FromWorld->Location.Equals({500.0f, 0.0f, 100.0f}));
    CHECK(FromWorld->Location.Equals(FromFrame->Location));
    CHECK(FromWorld->FocalPerHeight == doctest::Approx(FromFrame->FocalPerHeight));

    // Halfway between the origin, where the first step left the camera, and where the second left it
    CHECK(Between->Location.Equals({250.0f, 0.0f, 50.0f}));
}
