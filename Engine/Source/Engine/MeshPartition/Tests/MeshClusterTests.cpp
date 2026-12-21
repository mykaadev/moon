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
