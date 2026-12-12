#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Debug/MDebugCategories.h"
#include "Debug/MDebugDraw.h"
#include "Meshes/Library/FMeshes.h"
#include "Physics2D/MPhysics2D.h"
#include "Physics3D/MPhysics3D.h"
#include "Rendering/MRenderViews.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"
#include "ViewportPanel/Library/FViewport.h"
#include "ViewportPanel/Library/FViewportBadges.h"
#include "ViewportPanel/Library/FViewportDrawing.h"
#include "ViewportPanel/Library/FViewportEdits.h"
#include "ViewportPanel/Library/FViewportMenus.h"
#include "ViewportPanel/Library/FViewportScene.h"
#include "ViewportPanel/MEditorViewCamera.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

#include "ViewportTests.h"

#include <doctest/doctest.h>

TEST_CASE("A mesh is hit through its place, turn and scale, at the world's distance, by its triangles inside its box")
{
    // A square of two triangles in the mesh's YZ plane, at X = 10, half as wide as the box from -10 to 10
    FMeshData Square;
    Square.Vertices = {{.Position = {10.0f, -5.0f, -5.0f}}, {.Position = {10.0f, 5.0f, -5.0f}},
        {.Position = {10.0f, 5.0f, 5.0f}}, {.Position = {10.0f, -5.0f, 5.0f}}};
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

TEST_CASE("The viewport grid lies on the scene's plane, steps by the eye's height, and fades the finer step out as the eye rises")
{
    FViewportData Data;
    Data.GetPane().PictureSize = TestPicture;
    const FColor LineColor{100, 100, 100, 200};

    // The alpha of the line where X is Value, running along Y; -1 when there is none
    const auto Grid = [&Data, LineColor](float Height)
    {
        Data.GetPane().View.MoveTo({.View = EEditorView::Perspective,
            .Pitch = 60.0f,
            .Distance = Height / FMath::Sin(FMath::DegreesToRadians(60.0f))});
        return FViewportDrawing::GetGridLines(Data, FScenePlane{}, LineColor);
    };
    const auto AlphaAt = [](const TArray<FDebugShape>& Lines, float Value)
    {
        for (const FDebugShape& Line : Lines)
        {
            if (FMath::Abs(Line.From.X - Value) < 0.01f && FMath::Abs(Line.To.X - Value) < 0.01f)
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
    CHECK(AlphaAt(Low, 100.0f) == doctest::Approx(200.0f * (1.0f - FMath::Log10(1.1))).epsilon(0.02));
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
        const bool bSelection = static_cast<EBadgePicture>(Picture) == EBadgePicture::Ring;
        CHECK(FColor{Image.Pixels[Ring], Image.Pixels[Ring + 1], Image.Pixels[Ring + 2], 255}
            == (bSelection ? FColor::White() : SUI::GetStyle().Colors.EntityOther));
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

TEST_CASE("With Bounds shown, a viewport selection past 256 entities is one neutral box around them all; a few draw "
          "their own boxes, the main one again on top in perspective; without Bounds, meshes draw no box")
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
    Data.bShowBounds = true;
    Data.GetPane().PictureSize = TestPicture;
    Data.GetPane().View.MoveTo({.View = EEditorView::Perspective});
    const auto FindBounds = [](MEntity, FVector& OutMin, FVector& OutMax)
    {
        OutMin = FVector::One() * -10.0f;
        OutMax = FVector::One() * 10.0f;
        return true;
    };
    const FColor Accent{255, 160, 60, 255};
    const FColor Muted{160, 167, 180, 255};

    TArray<FDebugShape> Lines;
    FViewportScene::AddEntityLines(Lines, Data, Entities, Accent, Muted, FindBounds);
    REQUIRE(Lines.Num() == 12);
    CHECK(Lines[0].Color == Muted);
    float MinX = FMath::MaxFloat;
    float MaxX = -FMath::MaxFloat;
    for (const FDebugShape& Line : Lines)
    {
        MinX = FMath::Min(MinX, FMath::Min(Line.From.X, Line.To.X));
        MaxX = FMath::Max(MaxX, FMath::Max(Line.From.X, Line.To.X));
    }
    CHECK(MinX == doctest::Approx(-10.0f));
    CHECK(MaxX == doctest::Approx(29910.0f));

    // Three selected in perspective: their boxes hidden by the scene, and each again faintly on top
    Lines.Clear();
    FViewportScene::AddEntityLines(
        Lines, Data, TArrayView<const MEntity>(Entities.GetData(), 3), Accent, Muted, FindBounds);
    REQUIRE(Lines.Num() == 72);
    int32 OnTop = 0;
    for (const FDebugShape& Line : Lines)
    {
        OnTop += Line.bOnTop ? 1 : 0;
    }
    CHECK(OnTop == 36);

    // From above, all of them on top, once
    Lines.Clear();
    Data.GetPane().View.MoveTo({.View = EEditorView::Top});
    FViewportScene::AddEntityLines(
        Lines, Data, TArrayView<const MEntity>(Entities.GetData(), 3), Accent, Muted, FindBounds);
    REQUIRE(Lines.Num() == 36);
    for (const FDebugShape& Line : Lines)
    {
        CHECK(Line.bOnTop);
    }

    // Bounds off, as by default: the outline shows the selection, so meshes draw no box
    Lines.Clear();
    Data.bShowBounds = false;
    FViewportScene::AddEntityLines(
        Lines, Data, TArrayView<const MEntity>(Entities.GetData(), 3), Accent, Muted, FindBounds);
    CHECK(Lines.IsEmpty());
    FViewportScene::AddEntityLines(Lines, Data, Entities, Accent, Muted, FindBounds);
    CHECK(Lines.IsEmpty());
    CHECK_FALSE(FViewportData{}.bShowBounds);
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
    const FRenderFrame Lit = FViewportScene::MakeFrame(*World, Camera, TestPicture, MRenderViews::Lit);
    CHECK(Lit.bScene);
    CHECK(Lit.bSeveralSkies);
    CHECK_FALSE(Lit.bSeveralSuns);
    CHECK(Lit.bLocalLights);
    CHECK_FALSE(FViewportScene::MakeFrame(*World, Camera, TestPicture, {.Name = "unlit", .Label = "Unlit", .Output = ESceneViewMode::Unlit}).bLocalLights);
}

TEST_CASE("Snapping to the floor rests a box on the highest thing under it, on the ground when nothing is under it, "
          "and on nothing below the ground")
{
    // A table under one side and a lower one under the other: the box rests on the higher
    const float Tables[] = {80.0f, 120.0f, 80.0f};
    const TOptional<float> Table = FViewportEdits::PickFloor(Tables, 200.0f);
    REQUIRE(Table.IsSet());
    CHECK(Table.GetValue() == doctest::Approx(120.0f));

    // Something under it is found even below the ground
    const float Post[] = {-40.0f};
    const TOptional<float> Sunk = FViewportEdits::PickFloor(Post, -60.0f);
    REQUIRE(Sunk.IsSet());
    CHECK(Sunk.GetValue() == doctest::Approx(-40.0f));

    // With nothing under it: the ground, unless the box is more than a centimeter under it
    const TOptional<float> Ground = FViewportEdits::PickFloor({}, 200.0f);
    REQUIRE(Ground.IsSet());
    CHECK(Ground.GetValue() == doctest::Approx(0.0f));
    CHECK(FViewportEdits::PickFloor({}, -0.5f).IsSet());
    CHECK_FALSE(FViewportEdits::PickFloor({}, -30.0f).IsSet());
}

TEST_CASE("A camera made from the view under a moved, turned and evenly scaled parent sees the same shot, with the "
          "view's lens written to History")
{
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    const MEntity Root = World->CreateEntity("Root");
    Root.Add<FTransformComponent>({.Local = {{1000.0f, 200.0f, 50.0f},
                                       FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f), {2.0f, 2.0f, 2.0f}}});
    const MEntity Camera = World->CreateEntity("Camera");
    Camera.Add<FTransformComponent>();
    Camera.Add<FCameraComponent>({.Projection = ECameraProjection::Perspective});
    REQUIRE(Camera.SetParent(Root));
    World->RefreshTransforms();

    // In perspective: at the eye, looking along the view, with its field of view
    FViewportData Data;
    Data.GetPane().PictureSize = TestPicture;
    Data.GetPane().View.MoveTo({.View = EEditorView::Perspective,
        .Target = {300.0f, -900.0f, 80.0f},
        .Yaw = 140.0f,
        .Pitch = -20.0f,
        .Distance = 1200.0f});
    Data.GetPane().View.SetFieldOfView(50.0f);
    const FEditorViewPose Pose = Data.GetPane().View.GetFinalPose();
    Transactions.Begin("Camera from View", EChangeSource::Editor);
    Transactions.Modify(Camera);
    FViewportEdits::WriteCamera(Data, Transactions, Camera);
    Transactions.End();
    World->RefreshTransforms();
    const FTransform& Placed = Camera.Get<FTransformComponent>().World;
    CHECK(Placed.Location.Equals(Pose.GetEye(), 0.05f));
    CHECK(Placed.Rotation.RotateVector(FVector::Forward()).Equals(Pose.GetForward(), 0.0001f));
    CHECK(Placed.Rotation.RotateVector(FVector::Right()).Equals(Pose.GetRight(), 0.0001f));
    CHECK(Camera.Get<FCameraComponent>().FieldOfView == doctest::Approx(50.0f));
    REQUIRE(Transactions.Num() == 1);
    const TArray<FString>& Lines = Transactions.GetInfo(0).Commands;
    REQUIRE(Lines.Num() == 1);
    CHECK(Lines[0].Contains("--path=Camera.FieldOfView --value=50"));

    // In a flat view: at the point it centers on, its size the picture's shorter side, now flat itself
    Data.GetPane().View.SwitchView(EEditorView::Top, TestPicture);
    Data.GetPane().View.MoveTo({.View = EEditorView::Top, .Target = {200.0f, 300.0f, 0.0f}, .PixelsPerCentimeter = 0.5f});
    Transactions.Begin("Pilot Camera", EChangeSource::Editor);
    Transactions.Modify(Camera);
    FViewportEdits::WriteCamera(Data, Transactions, Camera);
    Transactions.End();
    World->RefreshTransforms();
    const FTransform& Flat = Camera.Get<FTransformComponent>().World;
    CHECK(Flat.Location.Equals({200.0f, 300.0f, 0.0f}, 0.05f));
    CHECK(Flat.Rotation.RotateVector(FVector::Forward()).Equals({0.0f, 0.0f, -1.0f}, 0.0001f));
    CHECK(Camera.Get<FCameraComponent>().Projection == ECameraProjection::Orthographic);
    CHECK(Camera.Get<FCameraComponent>().ViewSize == doctest::Approx(1800.0f));
    REQUIRE(Transactions.Num() == 2);
    const TArray<FString>& FlatLines = Transactions.GetInfo(1).Commands;
    REQUIRE(FlatLines.Num() == 2);
    CHECK(FlatLines[0].Contains("--path=Camera.Projection --value=Orthographic"));
    CHECK(FlatLines[1].Contains("--path=Camera.ViewSize --value=1800"));
}

TEST_CASE("The viewport's bar takes the modes with a bar order, by that order, and no other category")
{
    MDebugCategories Categories;
    Categories.Register({.Name = "second", .Label = "Second", .Group = "Test", .bMode = true, .BarOrder = 2});
    Categories.Register({.Name = "off", .Label = "Off", .Group = "Test", .bMode = true});
    Categories.Register({.Name = "first", .Label = "First", .Group = "Test", .bMode = true, .BarOrder = 1});
    Categories.Register({.Name = "overlay", .Label = "Overlay", .Group = "Test", .BarOrder = 3});
    MDebugDraw Debug;
    Debug.AddCategories(Categories);
    const TArray<const FDebugCategory*> Modes = FViewportMenus::GetBarModes(&Debug);
    REQUIRE(Modes.Num() == 2);
    CHECK(Modes[0]->Label == "First");
    CHECK(Modes[1]->Label == "Second");
    CHECK(FViewportMenus::GetBarModes(nullptr).IsEmpty());
}

TEST_CASE("The Collision toggle shows and hides every collision category together, and 3D colliders draw with them")
{
    TUniquePtr<MWorld> World = MWorld::Create(nullptr, EWorldKind::Edit);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    MDebugCategories Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    World->AddSubsystem<MPhysics3D>(ETickGroup::Physics);
    const MEntity Wall = World->CreateEntity("Wall");
    Wall.Add<FTransformComponent>();
    Wall.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Box});
    World->EditUpdate(0.0f);
    TArray<FDebugShape> Shapes;
    World->AddDebugShapes(Debug, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());
    CHECK_FALSE(FViewportMenus::IsCollisionShown(&Debug));

    FViewportMenus::ToggleCollision(&Debug);
    CHECK(FViewportMenus::IsCollisionShown(&Debug));
    for (const FStringView Name : {MDebugCategories::Colliders, MDebugCategories::Bodies, MDebugCategories::Triggers})
    {
        CHECK(Debug.IsShown(Name));
    }
    CHECK_FALSE(Debug.IsShown(MDebugCategories::Contacts));
    World->AddDebugShapes(Debug, 1.0f, Shapes);
    REQUIRE(Shapes.Num() == 12);
    CHECK(Shapes[0].Kind == EDebugShape::Line3D);

    FViewportMenus::ToggleCollision(&Debug);
    CHECK_FALSE(FViewportMenus::IsCollisionShown(&Debug));
    Shapes.Clear();
    World->AddDebugShapes(Debug, 1.0f, Shapes);
    CHECK(Shapes.IsEmpty());
}

TEST_CASE("An edit world makes the 2D physics for a 2D collider, and its collider draws while Collision is on")
{
    MComponentRegistry Types;
    MPhysics2D::RegisterComponents(Types);
    MPhysics2D::RegisterSubsystem(Types);
    TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldKind::Edit);
    MDebugDraw& Debug = World->AddSubsystem<MDebugDraw>(ETickGroup::PrePhysics);
    MDebugCategories Categories;
    Categories.RegisterPhysics();
    Debug.AddCategories(Categories);
    const MEntity Crate = World->CreateEntity("Crate");
    Crate.Add<FTransformComponent>();
    Crate.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Circle, .Radius = 8.0f});
    World->EditUpdate(0.0f);
    CHECK(World->Find<MPhysics2D>() != nullptr);

    FViewportMenus::ToggleCollision(&Debug);
    TArray<FDebugShape> Shapes;
    World->AddDebugShapes(Debug, 1.0f, Shapes);
    REQUIRE(Shapes.Num() == 1);
    CHECK(Shapes[0].Kind == EDebugShape::Circle);
    CHECK(Shapes[0].Radius == doctest::Approx(8.0f));
}
