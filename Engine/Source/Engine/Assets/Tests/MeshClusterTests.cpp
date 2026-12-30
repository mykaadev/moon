#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"

#include <doctest/doctest.h>

// Checks shared by the tests of clusters
class FMeshClusterTest final
{
public: // Functions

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
};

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

    // A box is closed, but light passes through one of glass
    for (const EMaterialKind Kind : {EMaterialKind::Solid, EMaterialKind::Glass})
    {
        FMeshData Box = LMeshesLibrary::MakeBox(100.0f);
        Box.Materials.SetNum(1);
        Box.Materials[0].Kind = Kind;
        Box.Sections[0].Material = 0;
        LMeshClustersLibrary::Cut(Box);
        CHECK(Box.Sections[0].bClosed == (Kind == EMaterialKind::Solid));
    }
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
