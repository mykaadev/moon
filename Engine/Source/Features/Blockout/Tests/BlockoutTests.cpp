#include "Blockout/Components/CBlockoutMeshComponent.h"
#include "Blockout/Libraries/LBlockoutMeshesLibrary.h"
#include "Blockout/Libraries/LBlockoutSolidsLibrary.h"
#include "Core/Misc/Libraries/LSystemLibrary.h"
#include "Core/Threading/Types/TAtomic.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Types/FPhysics3DSettings.h"
#include "World/Components/CStaticMeshComponent.h"
#include "MBlockoutTest.h"

// Keeps a worker busy for as long as it lives, so that what is started meanwhile waits
class MBusyWorker final
{
public: // Functions
    /** Takes a worker of InJobs */
    explicit MBusyWorker(MJobSystem& InJobs)
        : Jobs(InJobs)
        , Job(Jobs.Start(1, 1, [this](int32, int32, int32) { Hold(); }))
    {
    }

    MBusyWorker(const MBusyWorker&) = delete;
    MBusyWorker& operator=(const MBusyWorker&) = delete;

    /** Lets the worker go */
    ~MBusyWorker()
    {
        bBusy.Store(false);
        Jobs.Wait(Job);
    }

private: // Functions
    /** Returns once the worker may go */
    void Hold() const
    {
        while (bBusy.Load())
        {
            LSystemLibrary::YieldThread();
        }
    }

private: // Variables
    /** True until the worker may go */
    TAtomic<bool> bBusy = true;

    /** What the worker belongs to */
    MJobSystem& Jobs;

    /** What keeps it busy */
    FJobHandle Job;
};

/** The room inside Solid, in cubic meters */
static float GetVolume(const FBlockoutSolid& Solid)
{
    double Volume = 0.0;
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        const TArray<int32> Triangles = LBlockoutSolidsLibrary::Fill(Solid, Face);
        for (int32 Index = 0; Index + 2 < Triangles.Num(); Index += 3)
        {
            const FVector A = Solid.Points[Triangles[Index]];
            const FVector B = Solid.Points[Triangles[Index + 1]];
            const FVector C = Solid.Points[Triangles[Index + 2]];

            // Front triangles turn against their normal
            Volume -= static_cast<double>(FVector::DotProduct(A, FVector::CrossProduct(B, C))) / 6.0e6;
        }
    }
    return static_cast<float>(Volume);
}

/** A box of Size with its lowest corner at Corner */
static FBlockoutSolid MakeBox(const FVector& Corner, const FVector& Size)
{
    const FTransform Place(Corner + FVector(Size.X * 0.5f, Size.Y * 0.5f, 0.0f), FQuat::Identity(), FVector::One());
    return LBlockoutSolidsLibrary::Transform(FBlockoutBox().Make(Size), Place);
}

/** The face of Solid that faces Normal; the first of several */
static int32 FindFace(const FBlockoutSolid& Solid, const FVector& Normal)
{
    for (int32 Face = 0; Face < Solid.Faces.Num(); ++Face)
    {
        if (FVector::DotProduct(LBlockoutSolidsLibrary::GetNormal(Solid, Face), Normal) > 0.99f)
        {
            return Face;
        }
    }
    FAIL("No face faces that way");
    return IndexNone;
}

TEST_CASE("Every blockout form is closed, faces outward and fills the room it should")
{
    const FVector Size(400.0f, 200.0f, 300.0f);
    const auto Check = [&Size](const FBlockoutForm& Form, float Volume, float Error)
    {
        const FBlockoutSolid Solid = Form.Make(Size);
        CHECK(LBlockoutSolidsLibrary::IsClosed(Solid));
        CHECK(GetVolume(Solid) == doctest::Approx(Volume).epsilon(Error));
        FVector Min;
        FVector Max;
        LBlockoutSolidsLibrary::GetBounds(Solid, Min, Max);
        CHECK(Min.X == doctest::Approx(-200.0f));
        CHECK(Max.X == doctest::Approx(200.0f));
        CHECK(Min.Y == doctest::Approx(-100.0f));
        CHECK(Max.Y == doctest::Approx(100.0f));
        CHECK(Min.Z == doctest::Approx(0.0f).epsilon(0.001));
        CHECK(Max.Z == doctest::Approx(300.0f));
    };
    Check(FBlockoutBox(), 24.0f, 0.001f);
    Check(FBlockoutRamp(), 12.0f, 0.001f);
    Check(FBlockoutStairs(), 12.0f * 16.0f / 15.0f, 0.001f);
    Check(FBlockoutCylinder(), 24.0f * 3.1416f / 4.0f, 0.02f);
    Check(FBlockoutCone(), 8.0f * 3.1416f / 4.0f, 0.02f);
    FBlockoutCone Pyramid;
    Pyramid.Sides = 4;
    Check(Pyramid, 8.0f, 0.001f);

    // An opening 3 m wide that ends in a half circle at 2.5 m, 2 m deep
    Check(FBlockoutArch(), 24.0f - (3.0f * 1.0f + 3.1416f * 2.25f * 0.5f) * 2.0f, 0.02f);
}

TEST_CASE("An outline may turn either way, bend inward and be pushed down")
{
    const TArray<FVector2> Outline = {FVector2(0.0f, 0.0f), FVector2(300.0f, 0.0f), FVector2(300.0f, 100.0f),
        FVector2(100.0f, 100.0f), FVector2(100.0f, 300.0f), FVector2(0.0f, 300.0f)};
    TArray<FVector2> Turned;
    for (const FVector2 Point : Outline)
    {
        Turned.Insert(Point, 0);
    }
    for (const float Height : {200.0f, -200.0f})
    {
        CHECK(GetVolume(LBlockoutSolidsLibrary::MakePrism(Outline, Height)) == doctest::Approx(10.0f));
        CHECK(GetVolume(LBlockoutSolidsLibrary::MakePrism(Turned, Height)) == doctest::Approx(10.0f));
        CHECK(LBlockoutSolidsLibrary::IsClosed(LBlockoutSolidsLibrary::MakePrism(Turned, Height)));
    }
}

TEST_CASE("A window cut into a wall leaves flat faces around it that belong together, and what was cut can be filled again")
{
    const FBlockoutSolid Wall = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(400.0f, 20.0f, 300.0f));
    const FBlockoutSolid Hole = MakeBox(FVector(100.0f, -10.0f, 100.0f), FVector(200.0f, 40.0f, 100.0f));
    const FBlockoutSolid Cut = LBlockoutSolidsLibrary::Combine(Wall, Hole, EBlockoutCombine::Cut);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Cut));
    CHECK(GetVolume(Cut) == doctest::Approx(2.4f - 0.4f));

    // Two faces around the window on each side, the four other sides of the wall, and four in the window. The two faces
    // meet in two lines that end on the outline of the wall
    CHECK(Cut.Faces.Num() == 12);
    CHECK(Cut.Points.Num() == 20);
    const int32 Front = FindFace(Cut, FVector(0.0f, -1.0f, 0.0f));
    CHECK(LBlockoutSolidsLibrary::GatherFlat(Cut, Front).Num() == 2);

    // A sight line goes through the window, and meets the wall beside it
    CHECK(!LBlockoutSolidsLibrary::Raycast(Cut, FVector(200.0f, -500.0f, 150.0f), FVector(0.0f, 1.0f, 0.0f)).IsSet());
    const TOptional<FBlockoutHit> Beside =
        LBlockoutSolidsLibrary::Raycast(Cut, FVector(50.0f, -500.0f, 150.0f), FVector(0.0f, 1.0f, 0.0f));
    REQUIRE(Beside.IsSet());
    CHECK(Beside->Distance == doctest::Approx(500.0f));
    CHECK(Beside->Location.Y == doctest::Approx(0.0f));

    const FBlockoutSolid Plug = MakeBox(FVector(100.0f, 0.0f, 100.0f), FVector(200.0f, 20.0f, 100.0f));
    const FBlockoutSolid Filled = LBlockoutSolidsLibrary::Combine(Cut, Plug, EBlockoutCombine::Join);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Filled));
    CHECK(GetVolume(Filled) == doctest::Approx(2.4f));
}

TEST_CASE("A door that ends at the floor takes the edge of the wall with it")
{
    const FBlockoutSolid Wall = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(400.0f, 20.0f, 300.0f));
    const FBlockoutSolid Door = MakeBox(FVector(150.0f, 0.0f, 0.0f), FVector(100.0f, 20.0f, 200.0f));
    const FBlockoutSolid Cut = LBlockoutSolidsLibrary::Combine(Wall, Door, EBlockoutCombine::Cut);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Cut));
    CHECK(GetVolume(Cut) == doctest::Approx(2.4f - 0.4f));

    // Nothing of the wall is left under the door, so what a line from below meets is the top of the opening
    const TOptional<FBlockoutHit> Top = LBlockoutSolidsLibrary::Raycast(Cut, FVector(200.0f, 10.0f, -100.0f), FVector::Up());
    REQUIRE(Top.IsSet());
    CHECK(Top->Location.Z == doctest::Approx(200.0f));
}

TEST_CASE("Solids join without what is inside, and Keep leaves only what both share")
{
    const FBlockoutSolid A = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    const FBlockoutSolid B = MakeBox(FVector(100.0f, 100.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    const FBlockoutSolid Joined = LBlockoutSolidsLibrary::Combine(A, B, EBlockoutCombine::Join);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Joined));
    CHECK(GetVolume(Joined) == doctest::Approx(14.0f));
    const FBlockoutSolid Kept = LBlockoutSolidsLibrary::Combine(A, B, EBlockoutCombine::Keep);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Kept));
    CHECK(GetVolume(Kept) == doctest::Approx(2.0f));
    CHECK(Kept.Faces.Num() == 6);

    // Side by side they make one box, with the faces of both beside each other
    const FBlockoutSolid Next = MakeBox(FVector(200.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    const FBlockoutSolid Long = LBlockoutSolidsLibrary::Combine(A, Next, EBlockoutCombine::Join);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Long));
    CHECK(GetVolume(Long) == doctest::Approx(16.0f));
    CHECK(Long.Faces.Num() == 10);

    // A round hole through a box, cut again at an angle
    const FTransform Turned(FVector(100.0f, 100.0f, -50.0f), FQuat::FromAxisAngle(FVector::Up(), 0.3f), FVector::One());
    const FBlockoutSolid Pipe = LBlockoutSolidsLibrary::Transform(FBlockoutCylinder().Make(FVector(100.0f, 100.0f, 300.0f)), Turned);
    const FBlockoutSolid Bored = LBlockoutSolidsLibrary::Combine(A, Pipe, EBlockoutCombine::Cut);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Bored));
    CHECK(GetVolume(Bored) == doctest::Approx(8.0f - 2.0f * 3.1416f * 0.25f).epsilon(0.01));
    const FTransform Tilted(FVector(-50.0f, 100.0f, 60.0f), FQuat::FromAxisAngle(FVector::Right(), 1.3f), FVector::One());
    const FBlockoutSolid Slanted = LBlockoutSolidsLibrary::Transform(FBlockoutBox().Make(FVector(40.0f, 40.0f, 400.0f)), Tilted);
    const FBlockoutSolid Twice = LBlockoutSolidsLibrary::Combine(Bored, Slanted, EBlockoutCombine::Cut);
    CHECK(LBlockoutSolidsLibrary::IsClosed(Twice));
    CHECK(GetVolume(Twice) < GetVolume(Bored) - 0.1f);
}

TEST_CASE("Solids whose faces are a little bent cut, join and keep like others")
{
    const FBlockoutSolid Block = MakeBox(FVector(50.0f, 50.0f, 100.0f), FVector(100.0f, 100.0f, 200.0f));
    const auto Check = [](const FBlockoutSolid& Solid, float Volume)
    {
        CHECK(LBlockoutSolidsLibrary::IsClosed(Solid));
        CHECK(GetVolume(Solid) == doctest::Approx(Volume).epsilon(0.001));
    };
    for (const float Raise : {0.02f, 0.05f, 0.07f})
    {
        // One corner up by less than a millimeter: the whole top lies a little off its plane, too little for triangles
        FBlockoutSolid Bent = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
        const int32 Raised = Bent.Faces[FindFace(Bent, FVector::Up())].Corners[0];
        LBlockoutSolidsLibrary::MovePoints(Bent, {Raised}, FVector(0.0f, 0.0f, Raise));
        REQUIRE(Bent.Faces.Num() == 6);
        Check(LBlockoutSolidsLibrary::Combine(Bent, Block, EBlockoutCombine::Cut), 7.0f);
        Check(LBlockoutSolidsLibrary::Combine(Bent, Block, EBlockoutCombine::Join), 9.0f);
        Check(LBlockoutSolidsLibrary::Combine(Bent, Block, EBlockoutCombine::Keep), 1.0f);
        Check(LBlockoutSolidsLibrary::Combine(Block, Bent, EBlockoutCombine::Cut), 1.0f);
    }

    // The way through a place five kilometers off rounds every corner
    const FTransform Far(FVector(500000.0f, 300000.0f, 1000.0f), FQuat::FromAxisAngle(FVector::Up(), 0.3f), FVector::One());
    const FBlockoutSolid Pillar = FBlockoutCylinder().Make(FVector(200.0f, 200.0f, 200.0f));
    const FBlockoutSolid Rounded = LBlockoutSolidsLibrary::InverseTransform(LBlockoutSolidsLibrary::Transform(Pillar, Far), Far);
    const FBlockoutSolid Slab = MakeBox(FVector(-200.0f, -200.0f, 100.0f), FVector(400.0f, 400.0f, 200.0f));
    Check(LBlockoutSolidsLibrary::Combine(Rounded, Slab, EBlockoutCombine::Cut), GetVolume(Pillar) * 0.5f);
}

TEST_CASE("Faces are pulled, framed, sliced and taken away")
{
    FBlockoutSolid Box = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    const int32 Top = FindFace(Box, FVector::Up());

    // A framed top pushed in makes a box without a lid
    REQUIRE(LBlockoutSolidsLibrary::InsetFaces(Box, {Top}, 20.0f));
    CHECK(LBlockoutSolidsLibrary::IsClosed(Box));
    CHECK(Box.Faces.Num() == 10);
    CHECK(GetVolume(Box) == doctest::Approx(8.0f));
    CHECK(LBlockoutSolidsLibrary::GatherFlat(Box, Top).Num() == 1);
    CHECK(LBlockoutSolidsLibrary::GatherFlat(Box, 9).Num() == 4);
    LBlockoutSolidsLibrary::ExtrudeFaces(Box, {Top}, FVector(0.0f, 0.0f, -180.0f));
    CHECK(LBlockoutSolidsLibrary::IsClosed(Box));
    CHECK(GetVolume(Box) == doctest::Approx(8.0f - 1.6f * 1.6f * 1.8f));
    const FBlockoutSolid Before = Box;
    CHECK(!LBlockoutSolidsLibrary::InsetFaces(Box, {Top}, 90.0f));
    CHECK(Box == Before);

    // Sliced in half, one half of the top can go up alone
    FBlockoutSolid Sliced = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    CHECK(LBlockoutSolidsLibrary::GetSection(Sliced, FVector(50.0f, 0.0f, 0.0f), FVector::Forward()).Num() == 8);
    LBlockoutSolidsLibrary::Slice(Sliced, FVector(50.0f, 0.0f, 0.0f), FVector::Forward());
    CHECK(LBlockoutSolidsLibrary::IsClosed(Sliced));
    CHECK(Sliced.Faces.Num() == 10);
    CHECK(Sliced.Points.Num() == 12);
    CHECK(LBlockoutSolidsLibrary::GatherFlat(Sliced, FindFace(Sliced, FVector::Up())).Num() == 1);
    LBlockoutSolidsLibrary::ExtrudeFaces(Sliced, {FindFace(Sliced, FVector::Up())}, FVector(0.0f, 0.0f, 100.0f));
    CHECK(LBlockoutSolidsLibrary::IsClosed(Sliced));
    CHECK(GetVolume(Sliced) > 8.9f);

    // A corner pulled up bends the faces beside it, which become triangles
    FBlockoutSolid Bent = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    LBlockoutSolidsLibrary::MovePoints(Bent, {Bent.Faces[FindFace(Bent, FVector::Up())].Corners[0]}, FVector(0.0f, 0.0f, 100.0f));
    CHECK(LBlockoutSolidsLibrary::IsClosed(Bent));
    CHECK(Bent.Faces.Num() == 7);

    LBlockoutSolidsLibrary::DeleteFaces(Bent, {0});
    CHECK(!LBlockoutSolidsLibrary::IsClosed(Bent));
    FBlockoutSolid Room = MakeBox(FVector(0.0f, 0.0f, 0.0f), FVector(200.0f, 200.0f, 200.0f));
    LBlockoutSolidsLibrary::TurnInsideOut(Room);
    CHECK(GetVolume(Room) == doctest::Approx(-8.0f));
}

TEST_CASE("A blockout mesh draws one mesh for each material, and only a game world gives it collision")
{
    for (const EWorldType Kind : {EWorldType::Game, EWorldType::Edit})
    {
        const MBlockoutTest Test(Kind);
        const FEntity Entity = Test.MakeBox(FVector::Zero(), FVector(200.0f, 100.0f, 300.0f));
        CBlockoutMeshComponent& Mesh = Entity.EditComponent<CBlockoutMeshComponent>();
        Mesh.Solid.Faces[0].Material = FAssetId::FromHash(7);
        Mesh.Friction = 0.25f;
        Test.Step(3);
        TArray<FEntity> Children = LGeneratedChildrenLibrary::Gather(Entity);
        REQUIRE(Children.Num() == 2);
        const CStaticMeshComponent& Top = Children[0].GetComponent<CStaticMeshComponent>();
        CHECK(Top.Material == FAssetId::FromHash(7));
        const TSharedPtr<const FMeshData> Data = Test.Loader->LoadMeshData(Top.Mesh).GetValue();
        CHECK(Data->Vertices.Num() == 4);
        CHECK(Data->BoundsMin.Z == doctest::Approx(300.0f));
        CHECK(Data->Vertices[0].TextureCoordinate.X == doctest::Approx(LMathLibrary::Round(Data->Vertices[0].TextureCoordinate.X)));
        CHECK(!Data->Clusters.IsEmpty());
        CHECK(Children[1].HasComponent<CCollider3DComponent>() == (Kind == EWorldType::Game));
        if (Kind == EWorldType::Game)
        {
            CHECK(Children[1].GetComponent<CCollider3DComponent>().Friction == 0.25f);
        }

        // With one material again, only one mesh is left
        Entity.EditComponent<CBlockoutMeshComponent>().Solid.Faces[0].Material = FAssetId();
        Test.Step(3);
        Children = LGeneratedChildrenLibrary::Gather(Entity);
        REQUIRE(Children.Num() == 1);
        CHECK(Test.CountCorners(Children[0]) == 24);
    }
}

TEST_CASE("Bodies and lines meet a blockout mesh from outside")
{
    const MBlockoutTest Test;
    Test.World->CreateEntity("World Settings").AddComponent<FPhysics3DSettings>().Gravity = FVector(0.0f, 0.0f, -980.0f);
    (void)Test.MakeBox(FVector::Zero(), FVector(1000.0f, 1000.0f, 60.0f));
    TArray<FEntity> Bodies;
    for (const ECollider3DShape Shape : {ECollider3DShape::Sphere, ECollider3DShape::Capsule, ECollider3DShape::Box})
    {
        Bodies.Add(Test.MakeBody(FVector(static_cast<float>(Bodies.Num()) * 250.0f - 250.0f, 0.0f, 200.0f), Shape));
    }
    Test.Step(60);
    for (const FEntity Body : Bodies)
    {
        CHECK(Body.ComputeWorldTransform().Location.Z == doctest::Approx(110.0f).epsilon(0.02));
    }
    const TOptional<FHit3D> Top = Test.Physics->CastRay(FVector(0.0f, 300.0f, 500.0f), FVector(0.0f, 300.0f, -500.0f));
    REQUIRE(Top.IsSet());
    CHECK(Top->Point.Z == doctest::Approx(60.0f));
    const TOptional<FHit3D> Side = Test.Physics->CastRay(FVector(-900.0f, 300.0f, 30.0f), FVector(900.0f, 300.0f, 30.0f));
    REQUIRE(Side.IsSet());
    CHECK(Side->Point.X == doctest::Approx(-500.0f));
}

TEST_CASE("A blockout floor that comes while a game runs is solid in the next step, whoever builds it")
{
    MJobSystem Workers(1);
    for (MJobSystem* const Jobs : {static_cast<MJobSystem*>(nullptr), &Workers})
    {
        const MBlockoutTest Test(EWorldType::Game, Jobs);
        Test.Step();
        const FEntity Floor = Test.MakeBox(FVector::Zero(), FVector(1000.0f, 1000.0f, 60.0f));
        Test.World->FixedUpdate(1.0f / 60.0f);
        CHECK(Test.Physics->CastRay(FVector(0.0f, 0.0f, 500.0f), FVector(0.0f, 0.0f, -500.0f)).IsSet());
        CHECK(LGeneratedChildrenLibrary::Gather(Floor).Num() == 1);
    }
}

TEST_CASE("A blockout mesh keeps its look and its collision until the meshes for other materials are all built")
{
    const FAssetId Red = FAssetId::FromHash(7);
    const FAssetId Blue = FAssetId::FromHash(8);
    MJobSystem Jobs(1);
    const MBlockoutTest Test(EWorldType::Game, &Jobs);
    const FEntity Entity = Test.MakeBox(FVector::Zero(), FVector(200.0f, 200.0f, 200.0f));
    Test.Step(2);
    REQUIRE(LGeneratedChildrenLibrary::Gather(Entity).Num() == 1);

    // Changes the mesh while the only worker is busy, looks at it, and lets the worker go on
    const auto Change = [&](const auto& Edit, const auto& CheckBefore)
    {
        {
            const MBusyWorker Busy(Jobs);
            Edit(Entity.EditComponent<CBlockoutMeshComponent>());
            Test.Step(2);
            CHECK(Test.Blockout->IsLoading());
            CheckBefore(LGeneratedChildrenLibrary::Gather(Entity));
        }
        while (Test.Blockout->IsLoading())
        {
            Test.Step();
        }
    };

    // One face gets a material, and what is set for the whole mesh shows at once
    const auto Paint = [Red, Blue](CBlockoutMeshComponent& Mesh)
    {
        Mesh.Solid.Faces[0].Material = Red;
        Mesh.Material = Blue;
        Mesh.Friction = 0.25f;
    };
    Change(Paint, [&](const TArray<FEntity>& Children)
    {
        REQUIRE(Children.Num() == 1);
        CHECK(Children[0].GetComponent<CStaticMeshComponent>().Material == Blue);
        CHECK(Children[0].GetComponent<CCollider3DComponent>().Friction == 0.25f);
        CHECK(Test.CountCorners(Children[0]) == 24);
    });
    TArray<FEntity> Children = LGeneratedChildrenLibrary::Gather(Entity);
    REQUIRE(Children.Num() == 2);
    CHECK(Children[0].GetComponent<CStaticMeshComponent>().Material == Red);
    CHECK(Test.CountCorners(Children[0]) == 4);
    CHECK(Children[1].GetComponent<CStaticMeshComponent>().Material == Blue);
    CHECK(Test.CountCorners(Children[1]) == 20);

    // Taken away again, with another shape: no face goes missing meanwhile
    const auto Clear = [](CBlockoutMeshComponent& Mesh)
    {
        Mesh.Solid = FBlockoutBox().Make(FVector(200.0f, 200.0f, 400.0f));
    };
    Change(Clear, [&](const TArray<FEntity>& Kept)
    {
        REQUIRE(Kept.Num() == 2);
        CHECK(Kept[0].GetComponent<CStaticMeshComponent>().Material == Red);
        CHECK(Test.CountCorners(Kept[0]) + Test.CountCorners(Kept[1]) == 24);
    });
    Children = LGeneratedChildrenLibrary::Gather(Entity);
    REQUIRE(Children.Num() == 1);
    CHECK(Children[0].GetComponent<CStaticMeshComponent>().Material == Blue);
    CHECK(Test.CountCorners(Children[0]) == 24);
}
