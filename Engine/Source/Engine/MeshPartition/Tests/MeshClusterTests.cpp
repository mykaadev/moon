#include "Meshes/Library/FMeshes.h"
#include "Partition/Library/FMeshClusters.h"

#include <doctest/doctest.h>

// Checks shared by the tests of clusters
class FMeshClusterTest final
{
public: // Functions
    /** Checks that Set holds each triangle of Data once, in clusters of at most Most triangles in their boxes */
    static void CheckWhole(const FMeshData& Data, const FMeshClusterSet& Set, int32 Most)
    {
        TArray<int32> Seen;
        Seen.SetNum(Data.Indices.Num() / 3, 0);
        int32 Next = 0;
        for (const FMeshCluster& Cluster : Set.Clusters)
        {
            REQUIRE(Cluster.FirstTriangle == Next);
            REQUIRE(Cluster.TriangleCount > 0);
            REQUIRE(Cluster.TriangleCount <= Most);
            Next += Cluster.TriangleCount;
            for (int32 Index = 0; Index < Cluster.TriangleCount; ++Index)
            {
                const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Index];
                ++Seen[Triangle];
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const FVector Place =
                        Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3 + Corner])].Position;
                    REQUIRE(FVector::Max(FVector::Min(Place, Cluster.BoundsMax), Cluster.BoundsMin) == Place);
                    REQUIRE((Place - Cluster.Center).Length() <= Cluster.Radius * 1.0001f);
                }
            }
        }
        for (const int32 Triangle : FMeshes::GetFullTriangles(Data))
        {
            REQUIRE(Seen[Triangle] == 1);
        }
        CHECK(Next == FMeshes::GetFullTriangles(Data).Num());
    }

    /** The corners of Triangle of Data, one after the other, as positions */
    [[nodiscard]] static TArray<FVector> GetCorners(const FMeshData& Data, int32 Triangle)
    {
        TArray<FVector> Corners;
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            Corners.Add(Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3 + Corner])].Position);
        }
        return Corners;
    }

    /** The boxes First and Second as one mesh of one section */
    [[nodiscard]] static FMeshData Join(const FMeshData& First, const FMeshData& Second)
    {
        FMeshData Both = First;
        for (const uint32 Index : Second.Indices)
        {
            Both.Indices.Add(Index + static_cast<uint32>(First.Vertices.Num()));
        }
        Both.Vertices.Append(Second.Vertices);
        Both.Sections[0].IndexCount = static_cast<uint32>(Both.Indices.Num());
        FMeshes::Finish(Both);
        return Both;
    }

    /** Data with its triangles turned inside out */
    [[nodiscard]] static FMeshData TurnAround(FMeshData Data)
    {
        for (int32 Index = 0; Index < Data.Indices.Num(); Index += 3)
        {
            Swap(Data.Indices[Index + 1], Data.Indices[Index + 2]);
        }
        return Data;
    }

    /** True when Data's only section closes a solid once it is cut */
    [[nodiscard]] static bool IsClosed(FMeshData Data)
    {
        FMeshClusters::Cut(Data);
        REQUIRE(Data.Sections.Num() == 1);
        return Data.Sections[0].bClosed;
    }
};

TEST_CASE("A mesh splits into clusters and into pieces that hold each triangle once")
{
    const FMeshData Ball = FMeshes::MakeBall(100.0f);
    const int32 Triangles = FMeshes::GetFullTriangles(Ball).Num();
    REQUIRE(Triangles > 600);

    const FMeshClusterSet Small = FMeshClusters::Split(Ball);
    FMeshClusterTest::CheckWhole(Ball, Small, FMeshClusters::SmallCluster);
    CHECK(Small.Clusters.Num() < Triangles / 40);

    const FMeshClusterSet Large = FMeshClusters::SplitPieces(Ball, 600);
    FMeshClusterTest::CheckWhole(Ball, Large, 600);
    CHECK(Large.Clusters.Num() >= 2);
    CHECK(FMeshClusters::Split(FMeshData()).Clusters.IsEmpty());
}

TEST_CASE("A cluster that shows its back faces away, and one that shows its front does not")
{
    const FMeshData Plane = FMeshes::MakePlane(100.0f);
    const FMeshClusterSet Set = FMeshClusters::Split(Plane);
    REQUIRE(Set.Clusters.Num() == 1);
    CHECK(Set.Clusters[0].ConeAxis.Z > 0.99f);
    CHECK_FALSE(FMeshClusters::FacesAway(Set.Clusters[0], FVector(0.0f, 0.0f, 1000.0f)));
    CHECK(FMeshClusters::FacesAway(Set.Clusters[0], FVector(0.0f, 0.0f, -1000.0f)));

    // From one side of a ball, some clusters face away, but never one whose triangles can be seen
    const FMeshData Ball = FMeshes::MakeBall(100.0f);
    const FMeshClusterSet Around = FMeshClusters::Split(Ball);
    const FVector Eye(5000.0f, 0.0f, 100.0f);
    int32 Hidden = 0;
    for (const FMeshCluster& Cluster : Around.Clusters)
    {
        if (!FMeshClusters::FacesAway(Cluster, Eye))
        {
            continue;
        }
        ++Hidden;
        for (int32 Index = 0; Index < Cluster.TriangleCount; ++Index)
        {
            const int32 Triangle = Around.Triangles[Cluster.FirstTriangle + Index];
            const FMeshVertex& Vertex = Ball.Vertices[static_cast<int32>(Ball.Indices[Triangle * 3])];
            CHECK(FVector::DotProduct(Vertex.Normal, Eye - Vertex.Position) < 500.0f);
        }
    }
    CHECK(Hidden > 0);
}

TEST_CASE("After corners move, only the clusters that hold them change")
{
    FMeshData Ball = FMeshes::MakeBall(100.0f);
    FMeshClusterSet Set = FMeshClusters::Split(Ball);
    const FVector Low(40.0f, -200.0f, -10.0f);
    const FVector High(200.0f, 200.0f, 300.0f);
    CHECK(FMeshClusters::Update(Set, Ball, Low, High).IsEmpty());

    for (FMeshVertex& Vertex : Ball.Vertices)
    {
        if (Vertex.Position.X > 90.0f)
        {
            Vertex.Position.X += 25.0f;
        }
    }
    const TArray<int32> Changed = FMeshClusters::Update(Set, Ball, Low, High);
    CHECK_FALSE(Changed.IsEmpty());
    CHECK(Changed.Num() < Set.Clusters.Num());
    FMeshClusterTest::CheckWhole(Ball, Set, FMeshClusters::SmallCluster);
}

TEST_CASE("A piece becomes a mesh whose simpler levels keep its border, and its clusters keep to one level")
{
    // A flat sheet with a bump, wide enough for levels
    static constexpr int32 Cells = 24;
    FMeshData Sheet;
    for (int32 Y = 0; Y <= Cells; ++Y)
    {
        for (int32 X = 0; X <= Cells; ++X)
        {
            FMeshVertex Vertex;
            Vertex.Position = FVector(static_cast<float>(X) * 10.0f, static_cast<float>(Y) * 10.0f,
                X == Cells / 2 && Y == Cells / 2 ? 30.0f : 0.0f);
            Vertex.Normal = FVector::Up();
            Sheet.Vertices.Add(Vertex);
        }
    }
    for (int32 Y = 0; Y < Cells; ++Y)
    {
        for (int32 X = 0; X < Cells; ++X)
        {
            const uint32 At = static_cast<uint32>(Y * (Cells + 1) + X);
            const uint32 Next = At + static_cast<uint32>(Cells + 1);
            Sheet.Indices.Append({At, Next, At + 1, Next + 1, At + 1, Next});
        }
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Sheet.Indices.Num());
    Sheet.Sections.Add(Section);
    Sheet.Materials.Add({});
    FMeshes::Finish(Sheet);

    const FMeshClusterSet Set = FMeshClusters::SplitPieces(Sheet, 2000);
    REQUIRE(Set.Clusters.Num() == 1);
    const FMeshData Mesh = FMeshClusters::MakeMesh(Sheet, Set, 0, 4);
    CHECK(FMeshes::GetFullTriangles(Mesh).Num() == Cells * Cells * 2);
    REQUIRE(Mesh.Sections.Num() >= 2);
    CHECK(Mesh.LodErrors.Num() == Mesh.Sections.Num());
    for (int32 Level = 1; Level < Mesh.Sections.Num(); ++Level)
    {
        const FMeshSection& Simple = Mesh.Sections[Level];
        CHECK(Simple.IndexCount < Mesh.Sections[Level - 1].IndexCount);
        CHECK(Mesh.LodErrors[Level] >= Mesh.LodErrors[Level - 1]);

        // Every corner along the border is still used
        TSet<uint32> Used;
        for (uint32 Index = 0; Index < Simple.IndexCount; ++Index)
        {
            Used.Add(Mesh.Indices[static_cast<int32>(Simple.FirstIndex + Index)]);
        }
        int32 Border = 0;
        for (const uint32 Index : Used)
        {
            const FVector Place = Mesh.Vertices[static_cast<int32>(Index)].Position;
            const float Side = static_cast<float>(Cells) * 10.0f;
            Border += Place.X == 0.0f || Place.Y == 0.0f || Place.X == Side || Place.Y == Side ? 1 : 0;
        }
        CHECK(Border == Cells * 4);
    }

    // Its clusters hold every triangle of every level once, and know how far theirs strays
    const FMeshClusterSet Clusters = FMeshClusters::Split(Mesh);
    CHECK(Clusters.Triangles.Num() == Mesh.Indices.Num() / 3);
    TSet<int32> Sections;
    for (const FMeshCluster& Cluster : Clusters.Clusters)
    {
        const FMeshSection& From = Mesh.Sections[Cluster.Section];
        Sections.Add(Cluster.Section);
        CHECK(Cluster.Error == Mesh.LodErrors[From.Lod]);
        for (int32 Index = 0; Index < Cluster.TriangleCount; ++Index)
        {
            const uint32 First = static_cast<uint32>(Clusters.Triangles[Cluster.FirstTriangle + Index]) * 3;
            CHECK(First >= From.FirstIndex);
            CHECK(First < From.FirstIndex + From.IndexCount);
        }
    }
    CHECK(Sections.Num() == Mesh.Sections.Num());
}

TEST_CASE("The same mesh splits into the same clusters")
{
    const FMeshData Ball = FMeshes::MakeBall(100.0f);
    const FMeshClusterSet First = FMeshClusters::Split(Ball);
    const FMeshClusterSet Second = FMeshClusters::Split(Ball);
    CHECK(First.Triangles == Second.Triangles);
    REQUIRE(First.Clusters.Num() == Second.Clusters.Num());
    for (int32 Index = 0; Index < First.Clusters.Num(); ++Index)
    {
        CHECK(First.Clusters[Index].Key == Second.Clusters[Index].Key);
    }
}

TEST_CASE("Cutting a mesh orders its triangles by cluster and changes none of them")
{
    // Two levels in two sections, the second a smaller copy of the first
    const FMeshData Ball = FMeshes::MakeBall(100.0f);
    FMeshData Mesh = Ball;
    FMeshSection Simple = Mesh.Sections[0];
    Simple.FirstIndex = static_cast<uint32>(Mesh.Indices.Num());
    Simple.IndexCount = Simple.IndexCount / 6 * 3;
    Simple.Lod = 1;
    Mesh.Indices.Append(Ball.Indices.GetData(), static_cast<int32>(Simple.IndexCount));
    Mesh.Sections.Add(Simple);
    Mesh.LodErrors.SetNum(2);
    Mesh.LodErrors[1] = 2.0f;
    const FMeshData Before = Mesh;
    FMeshClusters::Cut(Mesh);
    CHECK(Mesh.Sections.Num() == 2);
    CHECK(Mesh.LodErrors == Before.LodErrors);
    CHECK(Mesh.BoundsMax == Before.BoundsMax);
    CHECK(Mesh.Vertices.Num() == Before.Vertices.Num());

    // The clusters of the full mesh fill its section from the first triangle to the last. The level made by hand
    // has none, and what the clusters make simpler lies after all sections
    REQUIRE(Mesh.Indices.Num() > Before.Indices.Num());
    int32 Next = 0;
    int32 Simpler = 0;
    for (const FMeshCluster& Cluster : Mesh.Clusters)
    {
        CHECK(Cluster.Section == 0);
        if (Cluster.Level == 0)
        {
            CHECK(Cluster.FirstTriangle == Next);
            CHECK(Cluster.Error == 0.0f);
            Next += Cluster.TriangleCount;
        }
        else
        {
            CHECK(Cluster.FirstTriangle * 3 >= Before.Indices.Num());
            CHECK(Cluster.Error > 0.0f);
            Simpler += Cluster.TriangleCount;
        }
    }
    CHECK(static_cast<uint32>(Next * 3) == Mesh.Sections[0].IndexCount);
    CHECK(Before.Indices.Num() + Simpler * 3 == Mesh.Indices.Num());

    // Each section has the triangles it had, each with its corners in the same order
    for (int32 Index = 0; Index < 2; ++Index)
    {
        CHECK(Mesh.Sections[Index].IndexCount == Before.Sections[Index].IndexCount);
        TArray<uint64> Triangles[2];
        for (int32 Side = 0; Side < 2; ++Side)
        {
            const FMeshData& Data = Side == 0 ? Before : Mesh;
            const FMeshSection& Section = Data.Sections[Index];
            for (uint32 At = Section.FirstIndex; At < Section.FirstIndex + Section.IndexCount; At += 3)
            {
                const uint32* const Corners = &Data.Indices[static_cast<int32>(At)];
                Triangles[Side].Add((static_cast<uint64>(Corners[0]) << 42) | (static_cast<uint64>(Corners[1]) << 21) | Corners[2]);
            }
            Triangles[Side].Sort();
        }
        CHECK(Triangles[0] == Triangles[1]);
    }

    // The tree of boxes names the triangles where they are now
    CHECK(Mesh.BvhTriangles.Num() == FMeshes::GetFullTriangles(Mesh).Num());
    CHECK(FMeshes::GetFullTriangles(Mesh).Num() == FMeshes::GetFullTriangles(Before).Num());
}

TEST_CASE("Only a solid with its fronts outside counts as closed")
{
    const FMeshData Box = FMeshes::MakeBox(100.0f);
    CHECK(FMeshClusterTest::IsClosed(Box));
    CHECK_FALSE(FMeshClusterTest::IsClosed(FMeshes::MakePlane(100.0f)));
    CHECK_FALSE(FMeshClusterTest::IsClosed(FMeshClusterTest::TurnAround(Box)));

    // Without one triangle light gets in
    FMeshData Open = Box;
    Open.Indices.SetNum(Open.Indices.Num() - 3);
    Open.Sections[0].IndexCount -= 3;
    CHECK_FALSE(FMeshClusterTest::IsClosed(Open));

    // One box apart from another is closed when both are
    FMeshData Far = FMeshes::MakeBox(30.0f);
    for (FMeshVertex& Vertex : Far.Vertices)
    {
        Vertex.Position.X += 500.0f;
    }
    CHECK(FMeshClusterTest::IsClosed(FMeshClusterTest::Join(Box, Far)));
    CHECK_FALSE(FMeshClusterTest::IsClosed(FMeshClusterTest::Join(Box, FMeshClusterTest::TurnAround(Far))));

    // A material with holes lets light through
    FMeshData Holes = Box;
    Holes.Materials[0].AlphaCutoff = 0.5f;
    CHECK_FALSE(FMeshClusterTest::IsClosed(Holes));
}

TEST_CASE("No cluster that faces away has a triangle that shows its front, from any side")
{
    // A lumpy ball, so that clusters bend both ways
    FMeshData Lump = FMeshes::MakeBall(100.0f);
    for (FMeshVertex& Vertex : Lump.Vertices)
    {
        const FVector& Place = Vertex.Position;
        Vertex.Position += Vertex.Normal
            * (12.0f * FMath::Sin(Place.X * 0.11f) * FMath::Cos(Place.Y * 0.09f) * FMath::Sin(Place.Z * 0.1f + 1.0f));
    }
    FMeshClusters::Cut(Lump);
    int32 Hidden = 0;
    int32 Wrong = 0;
    for (int32 Step = 0; Step < 200; ++Step)
    {
        // Places spread over balls around it, near and far
        const float Height = 1.0f - 2.0f * (static_cast<float>(Step) + 0.5f) / 200.0f;
        const float Turn = static_cast<float>(Step) * 2.39996f;
        const float Wide = FMath::Sqrt(1.0f - Height * Height);
        const FVector Way(Wide * FMath::Cos(Turn), Wide * FMath::Sin(Turn), Height);
        const FVector Eye = FVector(0.0f, 0.0f, 100.0f) + Way * (130.0f + static_cast<float>(Step % 7) * 400.0f);
        for (const FMeshCluster& Cluster : Lump.Clusters)
        {
            if (!FMeshClusters::FacesAway(Cluster, Eye))
            {
                continue;
            }
            ++Hidden;
            for (int32 Index = 0; Index < Cluster.TriangleCount; ++Index)
            {
                const TArray<FVector> Corners = FMeshClusterTest::GetCorners(Lump, Cluster.FirstTriangle + Index);
                const FVector Front = FVector::CrossProduct(Corners[2] - Corners[0], Corners[1] - Corners[0]);
                Wrong += FVector::DotProduct(Front, Eye - Corners[0]) > 0.01f * Front.Length() ? 1 : 0;
            }
        }
    }
    CHECK(Hidden > 1000);
    CHECK(Wrong == 0);
}

TEST_CASE("A cut mesh stays as it was when cooked meshes keep their version")
{
    // A sheet with bumps at whole numbers, so every computer makes the same one
    static constexpr int32 Cells = 40;
    FMeshData Sheet;
    for (int32 Place = 0; Place < (Cells + 1) * (Cells + 1); ++Place)
    {
        const int32 X = Place % (Cells + 1);
        const int32 Y = Place / (Cells + 1);
        FMeshVertex Vertex;
        Vertex.Position = FVector(static_cast<float>(X * 8), static_cast<float>(Y * 8), static_cast<float>(X * Y % 7));
        Vertex.Normal = FVector::Up();
        Sheet.Vertices.Add(Vertex);
        if (X < Cells && Y < Cells)
        {
            const uint32 At = static_cast<uint32>(Place);
            const uint32 Next = At + static_cast<uint32>(Cells + 1);
            Sheet.Indices.Append({At, Next, At + 1, Next + 1, At + 1, Next});
        }
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Sheet.Indices.Num());
    Sheet.Sections.Add(Section);
    FMeshes::Finish(Sheet);
    FMeshClusters::Cut(Sheet);

    // When this changes, cooked files hold other clusters than a new cook: raise FCookedFile::ImportVersion
    uint64 Hash = static_cast<uint64>(Sheet.Clusters.Num());
    for (const uint32 Index : Sheet.Indices)
    {
        Hash = HashCombine(Hash, static_cast<uint64>(Index));
    }
    for (const FMeshCluster& Cluster : Sheet.Clusters)
    {
        Hash = HashCombine(Hash, Cluster.Key);
    }
    CHECK(Hash == 0xD1ECBD74F81FAD55ull);
}
