#include "MTerrainTest.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Terrain/Components/CTerrainModifierComponent.h"
#include "Terrain/Components/CTerrainVolumeComponent.h"
#include "Terrain/Libraries/LTerrainChunksLibrary.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainVolumesLibrary.h"
#include "Terrain/Types/ETerrainVolumeUse.h"
#include "World/Components/CTransformComponent.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Types/FSplinePoint.h"

/** A volume of Shape at Location, with walls as rough as Roughness */
template <typename ShapeType>
static FTerrainVolumePlace MakePlace(const ShapeType& Shape, const FVector& Location, float Roughness = 0.0f)
{
    FTerrainVolumePlace Place;
    Place.Values.Shape = Shape;
    Place.Values.Roughness = Roughness;
    Place.Values.Bumps = 300.0f;
    Place.Source.Space.Location = Location;
    return Place;
}

/** Counts the edges of the whole ground's triangles that no neighbor shares, those around the terrain left out, and how
 * large the triangles are that face away from their corners' normals. Chunks have Quads squares a side */
static void CheckClosed(const FTerrainGround& Ground, int32 Quads)
{
    const int32 Chunks = LTerrainChunksLibrary::GetChunkCount(Ground.Columns, Quads);
    TMap<uint64, int32> Corners;
    TArray<FVector> Places;
    TMap<uint64, int32> Edges;
    double Turned = 0.0;
    double Whole = 0.0;
    for (int32 Chunk = 0; Chunk < Chunks * Chunks; ++Chunk)
    {
        const FMeshData Mesh = LTerrainChunksLibrary::Build(Ground, Chunk % Chunks, Chunk / Chunks, Quads);
        const FVector Origin = LTerrainChunksLibrary::GetChunkOrigin(Ground, Chunk % Chunks, Chunk / Chunks, Quads);
        TArray<int32> Numbers;
        for (const FMeshVertex& Vertex : Mesh.Vertices)
        {
            // Two chunks round the same place a little differently, so it may lie on either side of a step
            const FVector Point = Vertex.Position + Origin;
            int32 Number = IndexNone;
            const auto GetKey = [&Point](int32 Step)
            {
                const float Off = 0.02f;
                const FVector Moved = Point + FVector((Step & 1) != 0 ? Off : -Off, (Step & 2) != 0 ? Off : -Off, (Step & 4) != 0 ? Off : -Off);
                const uint64 X = static_cast<uint64>(LMathLibrary::Floor(Moved.X * 5.0f) + 1048576.0f);
                const uint64 Y = static_cast<uint64>(LMathLibrary::Floor(Moved.Y * 5.0f) + 1048576.0f);
                const uint64 Z = static_cast<uint64>(LMathLibrary::Floor(Moved.Z * 5.0f) + 1048576.0f);
                return X << 42 | Y << 21 | Z;
            };
            for (int32 Step = 0; Step < 8 && Number == IndexNone; ++Step)
            {
                const int32* const Known = Corners.Find(GetKey(Step));
                Number = Known != nullptr ? *Known : IndexNone;
            }
            if (Number == IndexNone)
            {
                Number = Places.Num();
                Places.Add(Point);
            }
            for (int32 Step = 0; Step < 8; ++Step)
            {
                Corners.FindOrAdd(GetKey(Step)) = Number;
            }
            Numbers.Add(Number);
        }
        for (int32 Corner = 0; Corner < Mesh.Indices.Num(); Corner += 3)
        {
            const int32 At[3] = {static_cast<int32>(Mesh.Indices[Corner]), static_cast<int32>(Mesh.Indices[Corner + 1]),
                static_cast<int32>(Mesh.Indices[Corner + 2])};
            for (int32 Side = 0; Side < 3; ++Side)
            {
                const int32 From = Numbers[At[Side]];
                const int32 To = Numbers[At[(Side + 1) % 3]];
                if (From != To)
                {
                    const uint64 Key = static_cast<uint64>(LMathLibrary::Min(From, To)) << 32 | static_cast<uint64>(LMathLibrary::Max(From, To));
                    Edges.FindOrAdd(Key) += From < To ? 1 : -1;
                }
            }
            const FVector Face = FVector::CrossProduct(Mesh.Vertices[At[2]].Position - Mesh.Vertices[At[0]].Position,
                Mesh.Vertices[At[1]].Position - Mesh.Vertices[At[0]].Position);
            const FVector Normals = Mesh.Vertices[At[0]].Normal + Mesh.Vertices[At[1]].Normal + Mesh.Vertices[At[2]].Normal;
            Whole += static_cast<double>(Face.Length());
            Turned += FVector::DotProduct(Face, Normals) < 0.0f ? static_cast<double>(Face.Length()) : 0.0;
        }
    }
    int32 Gaps = 0;
    const float Edge = Ground.Size.X * 0.5f - 1.0f;
    for (const auto& Pair : Edges)
    {
        const FVector& From = Places[static_cast<int32>(Pair.first >> 32)];
        const FVector& To = Places[static_cast<int32>(Pair.first & 0xFFFFFFFFu)];
        const bool bAround = (LMathLibrary::Abs(From.X) > Edge && LMathLibrary::Abs(To.X) > Edge) || (LMathLibrary::Abs(From.Y) > Edge && LMathLibrary::Abs(To.Y) > Edge);
        Gaps += Pair.second != 0 && !bAround ? 1 : 0;
    }
    CHECK(Gaps == 0);

    // Only at sharp rims, where a corner has one normal for both sides
    CHECK(Turned < Whole * 0.005);
}

TEST_CASE("No gap opens around caves, tunnels and arches, on the edges of chunks neither")
{
    FTerrainGround Ground = MTerrainTest::MakeGround();
    FTerrainBrush Brush;
    Brush.Radius = 2200.0f;
    MTerrainTest::Sculpt(Ground, Brush, FVector(200.0f, 100.0f, 0.0f), 0.6f);
    SUBCASE("On ground without overhangs")
    {
    }
    SUBCASE("On ground that leans out")
    {
        Brush.Radius = 900.0f;
        Brush.Push = ETerrainPush::Normal;
        MTerrainTest::Sculpt(Ground, Brush, FVector(1300.0f, 300.0f, 500.0f), 0.4f);
    }
    TArray<FTerrainVolumePlace> Places;
    FTerrainVolumePlace Tunnel = MakePlace(FTerrainTunnelShape(), FVector::Zero(), 40.0f);
    CSplineComponent Spline;
    Spline.Points.Add(FSplinePoint(FVector(-2700.0f, -900.0f, 30.0f), 400.0f));
    Spline.Points.Add(FSplinePoint(FVector(200.0f, 300.0f, 60.0f), 500.0f));
    Spline.Points.Add(FSplinePoint(FVector(2700.0f, -200.0f, 20.0f), 400.0f));
    Tunnel.Source.Spline = MSplinePath(Spline);
    Places.Add(Tunnel);
    Places.Add(MakePlace(FTerrainCaveShape(), FVector(200.0f, 500.0f, 200.0f), 80.0f));
    FTerrainVolumePlace Arch = MakePlace(FTerrainArchShape(), FVector(-1500.0f, 1400.0f, 100.0f), 60.0f);
    Arch.Values.Use = ETerrainVolumeUse::Add;
    Places.Add(Arch);
    Places.Add(MakePlace(FTerrainBoxShape(), FVector(0.0f, -1600.0f, -20.0f)));
    for (const float Detail : {100.0f, 34.0f})
    {
        Ground.Volumes = LTerrainVolumesLibrary::Make(Ground, Places, Detail, 0);
        REQUIRE(Ground.Volumes.IsValid());
        CHECK(Ground.Volumes->Finer == (Detail > 50.0f ? 1 : 3));
        CheckClosed(Ground, 16);
    }
}

/** The way down into a tunnel through a hill under Terrain, along X */
static FEntity AddTunnel(const MTerrainTest& Test, FEntity Terrain)
{
    const FEntity Entity = Test.World->CreateEntity("Tunnel");
    Entity.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 20.0f);
    CTerrainVolumeComponent Volume;
    Volume.Shape = FTerrainTunnelShape();
    Volume.Roughness = 0.0f;
    Entity.AddComponent(Volume);
    CSplineComponent Spline;
    Spline.Points.Add(FSplinePoint(FVector(-1500.0f, 0.0f, 0.0f), 400.0f));
    Spline.Points.Add(FSplinePoint(FVector(1500.0f, 0.0f, 0.0f), 400.0f));
    Entity.AddComponent(Spline);
    Entity.SetParent(Terrain);
    return Entity;
}

/** A hill under Terrain, 9 m high */
static void AddHill(const MTerrainTest& Test, FEntity Terrain)
{
    const FEntity Hill = Test.World->CreateEntity("Hill");
    Hill.AddComponent<CTransformComponent>();
    FTerrainCircleArea Circle;
    Circle.Radius = 700.0f;
    FTerrainRaiseAction Raise;
    Raise.Height = 900.0f;
    CTerrainModifierComponent Modifier;
    Modifier.Area = Circle;
    Modifier.Actions.Add(Raise);
    Modifier.Falloff = 600.0f;
    Hill.AddComponent(Modifier);
    Hill.SetParent(Terrain);
}

TEST_CASE("A tunnel leads through a hill, for lines and for bodies, and only what it touches is built anew")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    AddHill(Test, Terrain);
    Test.Step(3);
    const FVector Start(-3000.0f, 0.0f, 150.0f);
    const FVector Along(1.0f, 0.0f, 0.0f);
    CHECK(LTerrainSurfaceLibrary::Raycast(*Test.Terrains->FindGround(Terrain), Start, Along, 6000.0f).IsSet());
    CHECK(Test.Physics->CastRay(Start, Start + Along * 6000.0f).IsSet());

    const int32 Before = Test.Terrains->GetBuildCount(Terrain);
    const FEntity Tunnel = AddTunnel(Test, Terrain);
    Test.Step(3);
    const TSharedPtr<const FTerrainGround> Ground = Test.Terrains->FindGround(Terrain);
    CHECK(Ground->Volumes.IsValid());
    CHECK_FALSE(LTerrainSurfaceLibrary::Raycast(*Ground, Start, Along, 6000.0f).IsSet());
    CHECK_FALSE(Test.Physics->CastRay(Start, Start + Along * 6000.0f).IsSet());
    CHECK(Test.Terrains->GetBuildCount(Terrain) - Before <= 8);

    // From inside: the ceiling is 4 m above the floor, and the hill still lies on top
    const TOptional<float> Up = LTerrainSurfaceLibrary::Raycast(*Ground, FVector(0.0f, 0.0f, 100.0f), FVector::Up(), 5000.0f);
    REQUIRE(Up.IsSet());
    CHECK(*Up == doctest::Approx(320.0f).epsilon(0.05));
    const TOptional<float> Down =
        LTerrainSurfaceLibrary::Raycast(*Ground, FVector(0.0f, 0.0f, 3000.0f), FVector(0.0f, 0.0f, -1.0f), 5000.0f);
    REQUIRE(Down.IsSet());
    CHECK(*Down == doctest::Approx(2100.0f).epsilon(0.01));
    CHECK(Test.Physics->CastRay(FVector(0.0f, 0.0f, 100.0f), FVector(0.0f, 0.0f, 3000.0f)).IsSet());

    // Switched off, the hill is whole again
    Tunnel.SetActive(false);
    (void)Terrain.EditComponent<CTerrainComponent>();
    Test.Step(3);
    CHECK_FALSE(Test.Terrains->FindGround(Terrain)->Volumes.IsValid());
    CHECK(Test.Physics->CastRay(Start, Start + Along * 6000.0f).IsSet());
}

TEST_CASE("The walls of a tunnel show their surface, and so does the ground around its openings")
{
    MTerrainTest Test;
    const FEntity Terrain = Test.MakeTerrain();
    TArray<FMaterialLayer>& Layers = Terrain.EditComponent<CTerrainComponent>().Layers;
    Layers.SetNum(3);
    AddHill(Test, Terrain);
    AddTunnel(Test, Terrain).EditComponent<CTerrainVolumeComponent>().Surface = 3;
    Test.Step(3);
    const TSharedPtr<const FTerrainGround> Ground = Test.Terrains->FindGround(Terrain);
    REQUIRE(Ground->Volumes.IsValid());
    REQUIRE(Ground->Volumes->Surfaces.Num() == 1);
    int32 Walls = 0;
    for (int32 Chunk = 0; Chunk < 16; ++Chunk)
    {
        const FMeshData Mesh = LTerrainChunksLibrary::Build(*Ground, Chunk % 4, Chunk / 4, 32);
        for (const FMeshSection& Section : Mesh.Sections)
        {
            Walls += Section.Material == 1 ? static_cast<int32>(Section.IndexCount) / 3 : 0;
        }
    }
    CHECK(Walls > 500);

    // Paint lies around the opening at the foot of the hill, and none on its top or far away
    REQUIRE(Ground->Sculpt.IsValid());
    const auto FindPaint = [&Ground](float X, float Y)
    {
        const FVector2 Place = LTerrainSurfaceLibrary::ToGrid(*Ground, FVector2(X, Y));
        return LTerrainPaintsLibrary::FindSurface(*Ground->Sculpt, LMathLibrary::RoundToInt(Place.X), LMathLibrary::RoundToInt(Place.Y));
    };
    CHECK(FindPaint(-1300.0f, 200.0f) == 2);
    CHECK(FindPaint(0.0f, 0.0f) == IndexNone);
    CHECK(FindPaint(-3000.0f, 2000.0f) == IndexNone);
}
