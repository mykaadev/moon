#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Math/FMatrix44.h"
#include "Meshes/Library/FMeshes.h"
#include "Transactions/MTransactions.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportGizmo.h"
#include "ViewportPanel/Library/FViewportNavigation.h"
#include "ViewportPanel/Library/FViewportBadges.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

#include <cfloat>
#include <cmath>

// A picture 1600 by 900 pixels large, as the tests see the view
static constexpr FVector2 TestPicture{1600.0f, 900.0f};

// The checks the viewport's tests share
class FViewportTestMath final
{
public: // Functions
    FViewportTestMath() = delete;

    /** True when A and B are within Tolerance in every axis */
    [[nodiscard]] static bool IsNear(const FVector& A, const FVector& B, float Tolerance = 0.01f)
    {
        return std::fabs(A.X - B.X) <= Tolerance && std::fabs(A.Y - B.Y) <= Tolerance && std::fabs(A.Z - B.Z) <= Tolerance;
    }
};

TEST_CASE("The view camera's rotation turns X, Y and Z into its forward, right and up, in every view")
{
    for (const EEditorView View : {EEditorView::Perspective, EEditorView::Top, EEditorView::Bottom, EEditorView::Front, EEditorView::Back, EEditorView::Right, EEditorView::Left})
    {
        MEditorViewCamera Camera;
        Camera.MoveTo({.View = View, .Yaw = 25.0f, .Pitch = 40.0f});
        const FQuat Rotation = Camera.GetPose().GetRotation();
        CHECK(FViewportTestMath::IsNear(Rotation.RotateVector(FVector::Forward()), Camera.GetPose().GetForward()));
        CHECK(FViewportTestMath::IsNear(Rotation.RotateVector(FVector::Right()), Camera.GetPose().GetRight()));
        CHECK(FViewportTestMath::IsNear(Rotation.RotateVector(FVector::Up()), Camera.GetPose().GetUp()));
    }
}

TEST_CASE("A point projects to the same pixel through the overlay's camera as through the renderer's matrices, with the view's own lens and a piloted camera's")
{
    for (const float FieldOfView : {MEditorViewCamera::DefaultFieldOfView, 30.0f})
    {
        MEditorViewCamera Camera;
        Camera.MoveTo({.View = EEditorView::Perspective, .Target = {300.0f, -200.0f, 50.0f}, .Yaw = -35.0f, .Pitch = 30.0f, .Distance = 2500.0f});
        Camera.SetFieldOfView(FieldOfView);
        CHECK(Camera.GetFieldOfView() == doctest::Approx(FieldOfView));
        const FVector Eye = Camera.GetPose().GetEye();
        const FMatrix44 ViewProjection = FMatrix44::Perspective(FMath::DegreesToRadians(Camera.GetFieldOfView()), TestPicture.X / TestPicture.Y, 5.0f) * FMatrix44::View(FVector::Zero(), Camera.GetPose().GetRotation());
        for (const FVector& Point : {FVector{0.0f, 0.0f, 0.0f}, FVector{400.0f, 120.0f, 80.0f}, FVector{-150.0f, -600.0f, 10.0f}})
        {
            float Clip[4];
            ViewProjection.TransformPoint(Point - Eye, Clip);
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
    CHECK(FViewportTestMath::IsNear(Camera.GetPose().GetEye(), Eye, 0.1f));
    CHECK(Camera.GetPose().Yaw != -35.0f);

    const FVector Target = Camera.GetPose().Target;
    const float Distance = Camera.GetPose().Distance;
    Camera.Orbit({60.0f, 30.0f}, Target);
    CHECK(FViewportTestMath::IsNear(Camera.GetPose().Target, Target, 0.1f));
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
    CHECK(FViewportTestMath::IsNear(Camera.GetPose().GetEye(), Eye + Forward * 250.0f, 0.1f));

    // Up is the world's up, whichever way the view looks
    const FVector Before = Camera.GetPose().GetEye();
    Camera.Fly({0.0f, 0.0f, 500.0f});
    CHECK(FViewportTestMath::IsNear(Camera.GetPose().GetEye(), Before + FVector{0.0f, 0.0f, 500.0f}, 0.1f));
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
    Data.View.SwitchView(EEditorView::Perspective, TestPicture);
    CHECK_FALSE(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingLeft = true}));
    CHECK(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingMiddle = true}));
    Data.bFlying = true;
    CHECK(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingRight = true}));
    Data.bFlying = false;
    Data.bOrbiting = true;
    CHECK(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingLeft = true, .bAlt = true}));
    Data.bOrbiting = false;

    // A flat view pans with the cursor in sight, so the world stays under it
    Data.View.SwitchView(EEditorView::Top, TestPicture);
    CHECK_FALSE(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingMiddle = true}));
    CHECK_FALSE(FViewportNavigation::WantsMouseCapture(Data, {.bDraggingRight = true}));
}

TEST_CASE("Piloting stopped from another pane gives the pane that piloted its own lens back")
{
    FViewportData Data;
    Data.Panes.Add({});
    Data.Panes.Add({});
    FViewport::SelectPane(Data, 0);
    Data.PilotPane = 0;
    Data.View.SetFieldOfView(30.0f);
    FViewport::SelectPane(Data, 1);
    FViewportEdits::StopPiloting(Data);
    FViewport::SelectPane(Data, 0);
    CHECK(Data.View.GetFieldOfView() == doctest::Approx(MEditorViewCamera::DefaultFieldOfView));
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
        CHECK(FViewportTestMath::IsNear(Camera.GetPose().Target, (Min + Max) * 0.5f));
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
    const float FocalPerHeight = 0.5f / std::tan(FMath::DegreesToRadians(Camera.GetFieldOfView()) * 0.5f);
    CHECK(Camera.GetPose().Distance == doctest::Approx(FocalPerHeight * TestPicture.Y / 0.5f));
    Camera.SwitchView(EEditorView::Front, TestPicture);
    CHECK(Camera.GetPose().PixelsPerCentimeter == doctest::Approx(0.5f));
}

TEST_CASE("A mesh is hit through its place, turn and scale, at the world's distance, by its triangles inside its box")
{
    // A square of two triangles in the mesh's YZ plane, at X = 10, half as wide as the box from -10 to 10
    FMeshData Square;
    Square.Vertices = {{.Position = {10.0f, -5.0f, -5.0f}}, {.Position = {10.0f, 5.0f, -5.0f}}, {.Position = {10.0f, 5.0f, 5.0f}}, {.Position = {10.0f, -5.0f, 5.0f}}};
    Square.Indices = {0, 1, 2, 0, 2, 3};
    Square.Sections = {{.IndexCount = 6}};
    FMeshes::Finish(Square);
    const FVector BoundsMin{-10.0f, -10.0f, -10.0f};
    const FVector BoundsMax{10.0f, 10.0f, 10.0f};

    // Turned a quarter about Z, the square faces +Y; scaled twice, it lies 20 cm out, at Y = 520
    const FTransform Transform{{0.0f, 500.0f, 0.0f}, FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f), {2.0f, 2.0f, 2.0f}};
    const FViewRay FromAbove{.Start = {0.0f, 1000.0f, 0.0f}, .Direction = {0.0f, -1.0f, 0.0f}};
    const TOptional<float> Box = FViewportScene::IntersectMesh(FromAbove, Transform, BoundsMin, BoundsMax, nullptr);
    REQUIRE(Box.IsSet());
    CHECK(Box.GetValue() == doctest::Approx(480.0f).epsilon(0.001));
    const TOptional<float> Triangles = FViewportScene::IntersectMesh(FromAbove, Transform, BoundsMin, BoundsMax, &Square);
    REQUIRE(Triangles.IsSet());
    CHECK(Triangles.GetValue() == doctest::Approx(480.0f).epsilon(0.001));

    // From the other side the line passes the box's far face, and meets the square at the far end
    const FViewRay FromBelow{.Start = {0.0f, 0.0f, 0.0f}, .Direction = {0.0f, 1.0f, 0.0f}};
    const TOptional<float> Through = FViewportScene::IntersectMesh(FromBelow, Transform, BoundsMin, BoundsMax, &Square);
    REQUIRE(Through.IsSet());
    CHECK(Through.GetValue() == doctest::Approx(520.0f).epsilon(0.001));

    // Inside the box but beside the square, the triangles are missed though the box is hit
    const FViewRay Beside{.Start = {15.0f, 1000.0f, 0.0f}, .Direction = {0.0f, -1.0f, 0.0f}};
    CHECK(FViewportScene::IntersectMesh(Beside, Transform, BoundsMin, BoundsMax, nullptr).IsSet());
    CHECK_FALSE(FViewportScene::IntersectMesh(Beside, Transform, BoundsMin, BoundsMax, &Square).IsSet());
}

TEST_CASE("A box placed in the world is wrapped by the box of its turned corners")
{
    FVector Min;
    FVector Max;
    FViewportScene::TransformBox({{100.0f, 0.0f, 0.0f}, FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f), {1.0f, 1.0f, 1.0f}}, {-10.0f, -20.0f, 0.0f}, {10.0f, 20.0f, 5.0f}, Min, Max);
    CHECK(FViewportTestMath::IsNear(Min, {80.0f, -10.0f, 0.0f}));
    CHECK(FViewportTestMath::IsNear(Max, {120.0f, 10.0f, 5.0f}));
}

TEST_CASE("The viewport grid lies on the scene's plane, steps by the eye's height, and fades the finer step out as the eye rises")
{
    FViewportData Data;
    Data.PictureSize = TestPicture;
    const FColor LineColor{100, 100, 100, 200};

    // The alpha of the line where X is Value, running along Y; -1 when there is none
    const auto Grid = [&Data, LineColor](float Height)
    {
        Data.View.MoveTo({.View = EEditorView::Perspective, .Pitch = 60.0f, .Distance = Height / std::sin(FMath::DegreesToRadians(60.0f))});
        return FViewport::GetGridLines(Data, FScenePlane{}, LineColor);
    };
    const auto AlphaAt = [](const TArray<FDebugShape>& Lines, float Value)
    {
        for (const FDebugShape& Line : Lines)
        {
            if (std::fabs(Line.From.X - Value) < 0.01f && std::fabs(Line.To.X - Value) < 0.01f)
            {
                return static_cast<int32>(Line.Color.A);
            }
        }
        return -1;
    };

    // A little over 10 m up: a line every meter, nearly at full strength, every tenth at full; all on the ground, tested against the scene
    const TArray<FDebugShape> Low = Grid(1100.0f);
    for (const FDebugShape& Line : Low)
    {
        CHECK(Line.From.Z == 0.0f);
        CHECK(Line.To.Z == 0.0f);
        CHECK_FALSE(Line.bOnTop);
    }
    CHECK(AlphaAt(Low, 100.0f) == doctest::Approx(200.0f * (1.0f - std::log10(1.1f))).epsilon(0.02));
    CHECK(AlphaAt(Low, 1000.0f) == 200);
    CHECK(AlphaAt(Low, 50.0f) == -1);

    // Near 100 m up the meters have faded nearly away; past it they are gone and the ten meters take their place
    CHECK(AlphaAt(Grid(9000.0f), 100.0f) < 20);
    const TArray<FDebugShape> High = Grid(11000.0f);
    CHECK(AlphaAt(High, 100.0f) == -1);
    CHECK(AlphaAt(High, 1000.0f) > 180);
}

TEST_CASE("A viewport badge's picture is clear in its corners and opaque on its ring")
{
    for (int32 Picture = 0; Picture < static_cast<int32>(EBadgePicture::Count); ++Picture)
    {
        const FImage Image = FViewportBadges::MakeBadgeImage(static_cast<EBadgePicture>(Picture), 56);
        REQUIRE(Image.Width == 56);
        REQUIRE(Image.Height == 56);
        REQUIRE(Image.Pixels.Num() == 56 * 56 * 4);
        CHECK(Image.Pixels[3] == 0);
        CHECK(Image.Pixels[(56 * 56 - 1) * 4 + 3] == 0);

        // The ring, 12 of the badge's 28 units right of its middle
        const int32 Ring = (28 * 56 + 52) * 4;
        CHECK(Image.Pixels[Ring + 3] == 255);
        CHECK(FColor{Image.Pixels[Ring], Image.Pixels[Ring + 1], Image.Pixels[Ring + 2], 255} == FColor::FromHex(0xC5CAD3));
    }
}

TEST_CASE("In the viewport a dot marks only an entity with no mesh, sprite, light or camera, which carry badges or show themselves")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    const MEntity Empty = World->CreateEntity("Empty");
    const MEntity Mesh = World->CreateEntity("Mesh");
    Mesh.Add<FStaticMeshComponent>();
    const MEntity Sprite = World->CreateEntity("Sprite");
    Sprite.Add<FSpriteComponent>();
    const MEntity Lamp = World->CreateEntity("Lamp");
    Lamp.Add<FPointLightComponent>();
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FCameraComponent>();
    CHECK(FViewportScene::NeedsDot(Empty));
    CHECK_FALSE(FViewportScene::NeedsDot(Mesh));
    CHECK_FALSE(FViewportScene::NeedsDot(Sprite));
    CHECK_FALSE(FViewportScene::NeedsDot(Lamp));
    CHECK_FALSE(FViewportScene::NeedsDot(Camera));
    CHECK(FViewportScene::GetBadge(Lamp) == EBadgePicture::Point);
    CHECK(FViewportScene::GetBadge(Camera) == EBadgePicture::Camera);
    CHECK_FALSE(FViewportScene::GetBadge(Empty).IsSet());
}

TEST_CASE("A viewport selection past 256 entities is one box around them all; a few draw their own boxes, the main one again on top in perspective")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    TArray<MEntity> Entities;
    for (int32 Index = 0; Index < 300; ++Index)
    {
        const MEntity Entity = World->CreateEntity("Crate");
        Entity.Add<FTransformComponent>().Local.Location = {static_cast<float>(Index) * 100.0f, 0.0f, 0.0f};
        Entities.Add(Entity);
    }
    World->RefreshTransforms();
    FViewportData Data;
    Data.PictureSize = TestPicture;
    Data.View.MoveTo({.View = EEditorView::Perspective});
    const auto FindBounds = [](MEntity, FVector& OutMin, FVector& OutMax)
    {
        OutMin = FVector::One() * -10.0f;
        OutMax = FVector::One() * 10.0f;
        return true;
    };
    const FColor Accent{255, 160, 60, 255};

    TArray<FDebugShape> Lines;
    FViewportScene::AddEntityLines(Lines, Data, Entities, Entities[0], Accent, FindBounds);
    REQUIRE(Lines.Num() == 12);
    float MinX = FLT_MAX;
    float MaxX = -FLT_MAX;
    for (const FDebugShape& Line : Lines)
    {
        MinX = FMath::Min(MinX, FMath::Min(Line.From.X, Line.To.X));
        MaxX = FMath::Max(MaxX, FMath::Max(Line.From.X, Line.To.X));
    }
    CHECK(MinX == doctest::Approx(-10.0f));
    CHECK(MaxX == doctest::Approx(29910.0f));

    // Three selected in perspective: their boxes hidden by the scene, and the main one's again on top
    Lines.Clear();
    FViewportScene::AddEntityLines(Lines, Data, TArrayView<const MEntity>(Entities.GetData(), 3), Entities[0], Accent, FindBounds);
    REQUIRE(Lines.Num() == 48);
    int32 OnTop = 0;
    for (const FDebugShape& Line : Lines)
    {
        OnTop += Line.bOnTop ? 1 : 0;
    }
    CHECK(OnTop == 12);

    // From above, all of them on top, once
    Lines.Clear();
    Data.View.MoveTo({.View = EEditorView::Top});
    FViewportScene::AddEntityLines(Lines, Data, TArrayView<const MEntity>(Entities.GetData(), 3), Entities[0], Accent, FindBounds);
    REQUIRE(Lines.Num() == 36);
    for (const FDebugShape& Line : Lines)
    {
        CHECK(Line.bOnTop);
    }
}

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
    CHECK(FViewportGizmo::GetAxisDistance(Camera, TestPicture, FVector::Zero(), FVector::Forward(), Middle + AlongX * 40.0f) == doctest::Approx(40.0f).epsilon(0.001));

    // Moving across the axis moves nothing along it
    CHECK(FViewportGizmo::GetAxisDistance(Camera, TestPicture, FVector::Zero(), FVector::Forward(), Middle + AlongY * 70.0f) == doctest::Approx(0.0f).epsilon(0.001));

    // In perspective, the point under the mouse at the end of the drag lies on the axis
    MEditorViewCamera Perspective;
    Perspective.MoveTo({.View = EEditorView::Perspective});
    const FCameraView Angled = Perspective.GetCameraView();
    const FVector Origin{0.0f, 0.0f, 0.0f};
    const FVector2 Pixel = Angled.Project({250.0f, 0.0f, 0.0f}, TestPicture).Screen;
    CHECK(FViewportGizmo::GetAxisDistance(Angled, TestPicture, Origin, FVector::Forward(), Pixel) == doctest::Approx(250.0f).epsilon(0.001));
}

TEST_CASE("Dragging a gizmo square follows the mouse across its plane, and a ring turns the right way")
{
    MEditorViewCamera Perspective;
    Perspective.MoveTo({.View = EEditorView::Perspective});
    const FCameraView Camera = Perspective.GetCameraView();
    const FVector Point{120.0f, -80.0f, 0.0f};
    const TOptional<FVector> OnPlane = FViewportGizmo::GetPlanePoint(Camera, TestPicture, FVector::Zero(), FVector::Up(), Camera.Project(Point, TestPicture).Screen);
    REQUIRE(OnPlane.IsSet());
    CHECK(FViewportTestMath::IsNear(OnPlane.GetValue(), Point, 0.1f));

    // A drag from +X to +Y around +Z is a quarter turn the positive way
    const FVector2 From = Camera.Project({100.0f, 0.0f, 0.0f}, TestPicture).Screen;
    const FVector2 To = Camera.Project({0.0f, 100.0f, 0.0f}, TestPicture).Screen;
    CHECK(FViewportGizmo::GetRingAngle(Camera, TestPicture, FVector::Zero(), FVector::Up(), From, To) == doctest::Approx(FMath::Pi * 0.5f).epsilon(0.001));
    CHECK(FViewportGizmo::GetRingAngle(Camera, TestPicture, FVector::Zero(), FVector::Up(), To, From) == doctest::Approx(-FMath::Pi * 0.5f).epsilon(0.001));

    // From above, the same drag turns the same way
    MEditorViewCamera Top;
    Top.MoveTo({.View = EEditorView::Top, .PixelsPerCentimeter = 1.0f});
    const FCameraView Flat = Top.GetCameraView();
    CHECK(FViewportGizmo::GetRingAngle(Flat, TestPicture, FVector::Zero(), FVector::Up(), Flat.Project({100.0f, 0.0f, 0.0f}, TestPicture).Screen, Flat.Project({0.0f, 100.0f, 0.0f}, TestPicture).Screen) == doctest::Approx(FMath::Pi * 0.5f).epsilon(0.001));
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
    const TArray<FGizmoShape> Rings = FViewportGizmo::BuildShapes(Frame, EViewportTool::Rotate, Camera, TestPicture, 1.0f, EGizmoPart::None);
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
    for (const FEditorViewPose& Pose : {FEditorViewPose{.View = EEditorView::Perspective}, FEditorViewPose{.View = EEditorView::Perspective, .Target = {300.0f, -900.0f, 80.0f}, .Yaw = 140.0f, .Pitch = -20.0f, .Distance = 1200.0f}})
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
    CHECK_FALSE(FViewportTestMath::IsNear(Camera.GetPose().GetEye(), Eye, 1.0f));
    const FVector2 After = Camera.Project(Pivot, TestPicture).Screen;
    CHECK(After.X == doctest::Approx(Before.X).epsilon(0.0001));
    CHECK(After.Y == doctest::Approx(Before.Y).epsilon(0.0001));
    CHECK((Pivot - Camera.GetPose().GetEye()).Length() == doctest::Approx(Range).epsilon(0.0001));

    // The view now looks at the pivot's depth, so the wheel moves toward it
    CHECK(Camera.GetPose().Distance == doctest::Approx(FVector::DotProduct(Pivot - Camera.GetPose().GetEye(), Camera.GetPose().GetForward())).epsilon(0.0001));
}

TEST_CASE("A smooth frame approaches its goal, ends exactly where an instant frame does, reports the goal as its final pose, and stops where it is when the view is turned")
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
    CHECK_FALSE(FViewportTestMath::IsNear(Turned.GetPose().Target, Instant.GetPose().Target, 1.0f));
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

TEST_CASE("The view's frame marks several sky lights where they are placed, and Unlit is lit by no point or spot light")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    for (const char* const Name : {"Day", "Night"})
    {
        World->CreateEntity(Name).Add<FSkyLightComponent>();
    }
    World->RefreshTransforms();
    MEditorViewCamera Camera;
    const FRenderFrame Lit = FViewportScene::MakeFrame(*World, Camera, TestPicture, ESceneViewMode::Lit);
    CHECK(Lit.bScene);
    CHECK(Lit.bSeveralSkies);
    CHECK_FALSE(Lit.bSeveralSuns);
    CHECK(Lit.bLocalLights);
    CHECK_FALSE(FViewportScene::MakeFrame(*World, Camera, TestPicture, ESceneViewMode::Unlit).bLocalLights);
}

TEST_CASE("Snapping to the floor rests a box on the highest of five lines down from just above it, on the ground when nothing is under it, and on nothing below the ground")
{
    const FVector Min{-50.0f, -50.0f, 200.0f};
    const FVector Max{50.0f, 50.0f, 300.0f};

    // Five lines, each straight down from a centimeter above the box, inside its edges
    TArray<FViewRay> Lines;
    const TOptional<float> Ground = FViewportEdits::FindFloor(Min, Max, [&Lines](const FViewRay& Down) -> TOptional<float>
    {
        Lines.Add(Down);
        return {};
    });
    REQUIRE(Ground.IsSet());
    CHECK(Ground.GetValue() == doctest::Approx(0.0f));
    REQUIRE(Lines.Num() == 5);
    for (const FViewRay& Down : Lines)
    {
        CHECK(Down.Start.Z == doctest::Approx(301.0f));
        CHECK(FViewportTestMath::IsNear(Down.Direction, {0.0f, 0.0f, -1.0f}, 0.0001f));
        CHECK(Down.Start.X > Min.X);
        CHECK(Down.Start.X < Max.X);
        CHECK(Down.Start.Y > Min.Y);
        CHECK(Down.Start.Y < Max.Y);
    }

    // A table under one side only, and a lower one under the rest: the box rests on the higher
    const TOptional<float> Table = FViewportEdits::FindFloor(Min, Max, [](const FViewRay& Down) -> TOptional<float>
    {
        return Down.Start.X > 0.0f ? TOptional<float>(120.0f) : TOptional<float>(80.0f);
    });
    REQUIRE(Table.IsSet());
    CHECK(Table.GetValue() == doctest::Approx(120.0f));

    // Something under the middle alone is found too, even below the ground
    const TOptional<float> Post = FViewportEdits::FindFloor(Min, Max, [](const FViewRay& Down) -> TOptional<float>
    {
        return Down.Start.X == 0.0f && Down.Start.Y == 0.0f ? TOptional<float>(-40.0f) : TOptional<float>();
    });
    REQUIRE(Post.IsSet());
    CHECK(Post.GetValue() == doctest::Approx(-40.0f));

    // A box more than a centimeter under the ground, with nothing under it, has nothing to rest on
    const auto Nothing = [](const FViewRay&) -> TOptional<float> { return {}; };
    CHECK_FALSE(FViewportEdits::FindFloor({-50.0f, -50.0f, -30.0f}, {50.0f, 50.0f, 70.0f}, Nothing).IsSet());
    CHECK(FViewportEdits::FindFloor({-50.0f, -50.0f, -0.5f}, {50.0f, 50.0f, 70.0f}, Nothing).IsSet());
}

TEST_CASE("A camera made from the view under a moved, turned and scaled parent sees the same shot, with the view's lens written to History")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    const MEntity Root = World->CreateEntity("Root");
    Root.Add<FTransformComponent>({.Local = {{1000.0f, 200.0f, 50.0f}, FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f), {2.0f, 2.0f, 2.0f}}});
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    Camera.Add<FCameraComponent>({.Projection = ECameraProjection::Perspective});
    REQUIRE(Camera.SetParent(Root));
    World->RefreshTransforms();

    // In perspective: at the eye, looking along the view, with its field of view
    FViewportData Data;
    Data.PictureSize = TestPicture;
    Data.View.MoveTo({.View = EEditorView::Perspective, .Target = {300.0f, -900.0f, 80.0f}, .Yaw = 140.0f, .Pitch = -20.0f, .Distance = 1200.0f});
    Data.View.SetFieldOfView(50.0f);
    const FEditorViewPose Pose = Data.View.GetFinalPose();
    Transactions.Begin("Camera from View", EChangeSource::Editor);
    Transactions.Modify(Camera);
    FViewportEdits::WriteCamera(Data, Transactions, Camera);
    Transactions.End();
    World->RefreshTransforms();
    const FTransform& Placed = Camera.Get<FTransformComponent>().World;
    CHECK(FViewportTestMath::IsNear(Placed.Location, Pose.GetEye(), 0.05f));
    CHECK(FViewportTestMath::IsNear(Placed.Rotation.RotateVector(FVector::Forward()), Pose.GetForward(), 0.0001f));
    CHECK(FViewportTestMath::IsNear(Placed.Rotation.RotateVector(FVector::Right()), Pose.GetRight(), 0.0001f));
    CHECK(Camera.Get<FCameraComponent>().FieldOfView == doctest::Approx(50.0f));
    REQUIRE(Transactions.Num() == 1);
    const TArray<FString>& Lines = Transactions.GetInfo(0).Commands;
    REQUIRE(Lines.Num() == 1);
    CHECK(Lines[0].Contains("--path=Camera.FieldOfView --value=50"));

    // In a flat view: at the point it centers on, its size the picture's shorter side, now flat itself
    Data.View.SwitchView(EEditorView::Top, TestPicture);
    Data.View.MoveTo({.View = EEditorView::Top, .Target = {200.0f, 300.0f, 0.0f}, .PixelsPerCentimeter = 0.5f});
    Transactions.Begin("Pilot Camera", EChangeSource::Editor);
    Transactions.Modify(Camera);
    FViewportEdits::WriteCamera(Data, Transactions, Camera);
    Transactions.End();
    World->RefreshTransforms();
    CHECK(FViewportTestMath::IsNear(Camera.Get<FTransformComponent>().World.Location, {200.0f, 300.0f, 0.0f}, 0.05f));
    CHECK(Camera.Get<FCameraComponent>().Projection == ECameraProjection::Orthographic);
    CHECK(Camera.Get<FCameraComponent>().ViewSize == doctest::Approx(1800.0f));
    REQUIRE(Transactions.Num() == 2);
    const TArray<FString>& FlatLines = Transactions.GetInfo(1).Commands;
    REQUIRE(FlatLines.Num() == 2);
    CHECK(FlatLines[0].Contains("--path=Camera.Projection --value=Orthographic"));
    CHECK(FlatLines[1].Contains("--path=Camera.ViewSize --value=1800"));
}
