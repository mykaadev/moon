#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"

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
        for (const int32 Triangle : LMeshesLibrary::GetFullTriangles(Data))
        {
            REQUIRE(Seen[Triangle] == 1);
        }
        CHECK(Next == LMeshesLibrary::GetFullTriangles(Data).Num());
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
        LMeshesLibrary::Finish(Both);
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
        LMeshClustersLibrary::Cut(Data);
        REQUIRE(Data.Sections.Num() == 1);
        return Data.Sections[0].bClosed;
    }
};

TEST_CASE("A mesh splits into clusters and into pieces that hold each triangle once")
{
    const FMeshData Ball = LMeshesLibrary::MakeBall(100.0f);
    const int32 Triangles = LMeshesLibrary::GetFullTriangles(Ball).Num();
    REQUIRE(Triangles > 600);

    const FMeshClusterSet Small = LMeshClustersLibrary::Split(Ball);
    FMeshClusterTest::CheckWhole(Ball, Small, LMeshClustersLibrary::SmallCluster);
    CHECK(Small.Clusters.Num() < Triangles / 40);

    const FMeshClusterSet Large = LMeshClustersLibrary::SplitPieces(Ball, 600);
    FMeshClusterTest::CheckWhole(Ball, Large, 600);
    CHECK(Large.Clusters.Num() >= 2);
    CHECK(LMeshClustersLibrary::Split(FMeshData()).Clusters.IsEmpty());
}

TEST_CASE("A cluster that shows its back faces away, and one that shows its front does not")
{
    const FMeshData Plane = LMeshesLibrary::MakePlane(100.0f);
    const FMeshClusterSet Set = LMeshClustersLibrary::Split(Plane);
    REQUIRE(Set.Clusters.Num() == 1);
    CHECK(Set.Clusters[0].ConeAxis.Z > 0.99f);
    CHECK_FALSE(LMeshClustersLibrary::FacesAway(Set.Clusters[0], FVector(0.0f, 0.0f, 1000.0f)));
    CHECK(LMeshClustersLibrary::FacesAway(Set.Clusters[0], FVector(0.0f, 0.0f, -1000.0f)));

    // From one side of a ball, some clusters face away, but never one whose triangles can be seen
    const FMeshData Ball = LMeshesLibrary::MakeBall(100.0f);
    const FMeshClusterSet Around = LMeshClustersLibrary::Split(Ball);
    const FVector Eye(5000.0f, 0.0f, 100.0f);
    int32 Hidden = 0;
    for (const FMeshCluster& Cluster : Around.Clusters)
    {
        if (!LMeshClustersLibrary::FacesAway(Cluster, Eye))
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
    FMeshData Ball = LMeshesLibrary::MakeBall(100.0f);
    FMeshClusterSet Set = LMeshClustersLibrary::Split(Ball);
    const FVector Low(40.0f, -200.0f, -10.0f);
    const FVector High(200.0f, 200.0f, 300.0f);
    CHECK(LMeshClustersLibrary::Update(Set, Ball, Low, High).IsEmpty());

    for (FMeshVertex& Vertex : Ball.Vertices)
    {
        if (Vertex.Position.X > 90.0f)
        {
            Vertex.Position.X += 25.0f;
        }
    }
    const TArray<int32> Changed = LMeshClustersLibrary::Update(Set, Ball, Low, High);
    CHECK_FALSE(Changed.IsEmpty());
    CHECK(Changed.Num() < Set.Clusters.Num());
    FMeshClusterTest::CheckWhole(Ball, Set, LMeshClustersLibrary::SmallCluster);
}

TEST_CASE("The pieces of a mesh hold each of its triangles once, with its materials")
{
    const FMeshData Ball = LMeshesLibrary::MakeBall(100.0f);
    const FMeshClusterSet Set = LMeshClustersLibrary::SplitPieces(Ball, 600);
    REQUIRE(Set.Clusters.Num() > 1);
    int32 Triangles = 0;
    for (int32 Index = 0; Index < Set.Clusters.Num(); ++Index)
    {
        const FMeshData Piece = LMeshClustersLibrary::MakeMesh(Ball, Set, Index);
        CHECK(Piece.Materials.Num() == Ball.Materials.Num());
        CHECK(Piece.BoundsMax.Z <= Ball.BoundsMax.Z);
        Triangles += LMeshesLibrary::GetFullTriangles(Piece).Num();
    }
    CHECK(Triangles == LMeshesLibrary::GetFullTriangles(Ball).Num());
}

TEST_CASE("The same mesh splits into the same clusters")
{
    const FMeshData Ball = LMeshesLibrary::MakeBall(100.0f);
    const FMeshClusterSet First = LMeshClustersLibrary::Split(Ball);
    const FMeshClusterSet Second = LMeshClustersLibrary::Split(Ball);
    CHECK(First.Triangles == Second.Triangles);
    REQUIRE(First.Clusters.Num() == Second.Clusters.Num());
    for (int32 Index = 0; Index < First.Clusters.Num(); ++Index)
    {
        CHECK(First.Clusters[Index].Key == Second.Clusters[Index].Key);
    }
}

TEST_CASE("Cutting a mesh orders its triangles by cluster and changes none of them")
{
    // Two sections with one material each, the second with half of the ball
    const FMeshData Ball = LMeshesLibrary::MakeBall(100.0f);
    FMeshData Mesh = Ball;
    FMeshSection Half = Mesh.Sections[0];
    Half.FirstIndex = static_cast<uint32>(Mesh.Indices.Num());
    Half.IndexCount = Half.IndexCount / 6 * 3;
    Half.Material = 1;
    Mesh.Indices.Append(Ball.Indices.GetData(), static_cast<int32>(Half.IndexCount));
    Mesh.Sections.Add(Half);
    Mesh.Materials.Add({});
    const FMeshData Before = Mesh;
    LMeshClustersLibrary::Cut(Mesh);
    CHECK(Mesh.Sections.Num() == 2);
    CHECK(Mesh.BoundsMax == Before.BoundsMax);
    CHECK(Mesh.Vertices.Num() == Before.Vertices.Num());

    // The clusters of the full mesh fill each section from the first triangle to the last, and what they make
    // simpler lies after all sections
    REQUIRE(Mesh.Indices.Num() > Before.Indices.Num());
    int32 Next[2] = {0, 0};
    int32 Simpler = 0;
    for (const FMeshCluster& Cluster : Mesh.Clusters)
    {
        const int32 First = static_cast<int32>(Mesh.Sections[Cluster.Section].FirstIndex / 3);
        if (Cluster.Level == 0)
        {
            CHECK(Cluster.FirstTriangle == First + Next[Cluster.Section]);
            CHECK(Cluster.Error == 0.0f);
            Next[Cluster.Section] += Cluster.TriangleCount;
        }
        else
        {
            CHECK(Cluster.FirstTriangle * 3 >= Before.Indices.Num());
            CHECK(Cluster.Error > 0.0f);
            Simpler += Cluster.TriangleCount;
        }
    }
    CHECK(static_cast<uint32>(Next[0] * 3) == Mesh.Sections[0].IndexCount);
    CHECK(static_cast<uint32>(Next[1] * 3) == Mesh.Sections[1].IndexCount);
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
    CHECK(Mesh.BvhTriangles.Num() == LMeshesLibrary::GetFullTriangles(Mesh).Num());
    CHECK(LMeshesLibrary::GetFullTriangles(Mesh).Num() == LMeshesLibrary::GetFullTriangles(Before).Num());
}

TEST_CASE("Only a solid with its fronts outside counts as closed")
{
    const FMeshData Box = LMeshesLibrary::MakeBox(100.0f);
    CHECK(FMeshClusterTest::IsClosed(Box));
    CHECK_FALSE(FMeshClusterTest::IsClosed(LMeshesLibrary::MakePlane(100.0f)));
    CHECK_FALSE(FMeshClusterTest::IsClosed(FMeshClusterTest::TurnAround(Box)));

    // Without one triangle light gets in
    FMeshData Open = Box;
    Open.Indices.SetNum(Open.Indices.Num() - 3);
    Open.Sections[0].IndexCount -= 3;
    CHECK_FALSE(FMeshClusterTest::IsClosed(Open));

    // One box apart from another is closed when both are
    FMeshData Far = LMeshesLibrary::MakeBox(30.0f);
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
    FMeshData Lump = LMeshesLibrary::MakeBall(100.0f);
    for (FMeshVertex& Vertex : Lump.Vertices)
    {
        const FVector& Place = Vertex.Position;
        Vertex.Position += Vertex.Normal
            * (12.0f * LMathLibrary::Sin(Place.X * 0.11f) * LMathLibrary::Cos(Place.Y * 0.09f) * LMathLibrary::Sin(Place.Z * 0.1f + 1.0f));
    }
    LMeshClustersLibrary::Cut(Lump);
    int32 Hidden = 0;
    int32 Wrong = 0;
    for (int32 Step = 0; Step < 200; ++Step)
    {
        // Places spread over balls around it, near and far
        const float Height = 1.0f - 2.0f * (static_cast<float>(Step) + 0.5f) / 200.0f;
        const float Turn = static_cast<float>(Step) * 2.39996f;
        const float Wide = LMathLibrary::Sqrt(1.0f - Height * Height);
        const FVector Way(Wide * LMathLibrary::Cos(Turn), Wide * LMathLibrary::Sin(Turn), Height);
        const FVector Eye = FVector(0.0f, 0.0f, 100.0f) + Way * (130.0f + static_cast<float>(Step % 7) * 400.0f);
        for (const FMeshCluster& Cluster : Lump.Clusters)
        {
            if (!LMeshClustersLibrary::FacesAway(Cluster, Eye))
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
    LMeshesLibrary::Finish(Sheet);
    LMeshClustersLibrary::Cut(Sheet);

    // When this changes, cooked files hold other clusters than a new cook: raise LCookedFileLibrary::ImportVersion
    uint64 Hash = static_cast<uint64>(Sheet.Clusters.Num());
    for (const uint32 Index : Sheet.Indices)
    {
        Hash = HashCombine(Hash, static_cast<uint64>(Index));
    }
    for (const FMeshCluster& Cluster : Sheet.Clusters)
    {
        Hash = HashCombine(Hash, Cluster.Key);
    }
    CHECK(Hash == 0x9025351D5881DBC6ull);
}
