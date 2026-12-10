#include "Containers/TArray.h"
#include "Math/Library/FMath.h"

#include <doctest/doctest.h>
#include <meshoptimizer.h>

// A square of Cells by Cells quads, two triangles each, one unit apart. Its edge lies flat at
// z = 0 and its inside rises in a gentle bump, so simplifying it has an error to measure
class FMeshoptimizerTest final
{
public: // Functions
    FMeshoptimizerTest()
    {
        for (uint32 Y = 0; Y <= Cells; ++Y)
        {
            for (uint32 X = 0; X <= Cells; ++X)
            {
                const float Height = BumpHeight * FMath::Sin(FMath::Pi * static_cast<float>(X) / Cells)
                    * FMath::Sin(FMath::Pi * static_cast<float>(Y) / Cells);
                Positions.Add(static_cast<float>(X));
                Positions.Add(static_cast<float>(Y));
                Positions.Add(Height);
            }
        }
        for (uint32 Y = 0; Y < Cells; ++Y)
        {
            for (uint32 X = 0; X < Cells; ++X)
            {
                const uint32 Corner = Y * (Cells + 1) + X;
                const uint32 Quad[] = {Corner, Corner + 1, Corner + Cells + 2, Corner, Corner + Cells + 2,
                    Corner + Cells + 1};
                for (const uint32 Index : Quad)
                {
                    Indices.Add(Index);
                }
            }
        }
    }

    /** How many corners the square has */
    [[nodiscard]] size_t GetVertexCount() const { return static_cast<size_t>(Positions.Num() / 3); }

    /** How many indices the square has, three for each triangle */
    [[nodiscard]] size_t GetIndexCount() const { return static_cast<size_t>(Indices.Num()); }

    /** True when the corner Index lies on the square's edge */
    [[nodiscard]] static bool IsBorder(uint32 Index)
    {
        const uint32 X = Index % (Cells + 1);
        const uint32 Y = Index / (Cells + 1);
        return X == 0 || Y == 0 || X == Cells || Y == Cells;
    }

    /** Cuts the square into clusters, with the output arrays sized as meshoptimizer documents and trimmed after */
    void BuildClusters(
        TArray<meshopt_Meshlet>& OutClusters, TArray<uint32>& OutVertices, TArray<uint8>& OutTriangles) const
    {
        const size_t Bound = meshopt_buildMeshletsBound(GetIndexCount(), MaxVertices, MaxTriangles);
        OutClusters.SetNum(static_cast<int32>(Bound));
        OutVertices.SetNum(static_cast<int32>(Bound * MaxVertices));
        OutTriangles.SetNum(static_cast<int32>(Bound * MaxTriangles * 3));
        const size_t Count = meshopt_buildMeshlets(OutClusters.GetData(), OutVertices.GetData(), OutTriangles.GetData(),
            Indices.GetData(), GetIndexCount(), Positions.GetData(), GetVertexCount(), sizeof(float) * 3, MaxVertices,
            MaxTriangles, 0.0f);
        OutClusters.SetNum(static_cast<int32>(Count));
        if (Count > 0)
        {
            const meshopt_Meshlet& Last = OutClusters.Last();
            OutVertices.SetNum(static_cast<int32>(Last.vertex_offset + Last.vertex_count));
            OutTriangles.SetNum(static_cast<int32>(Last.triangle_offset + Last.triangle_count * 3));
        }
    }

    /** The corners of every triangle of each cluster in turn, as meshoptimizer's partitioning reads them */
    [[nodiscard]] static TArray<uint32> GetClusterIndices(const TArray<meshopt_Meshlet>& Clusters,
        const TArray<uint32>& Vertices, const TArray<uint8>& Triangles, TArray<uint32>& OutCounts)
    {
        TArray<uint32> ClusterIndices;
        for (const meshopt_Meshlet& Cluster : Clusters)
        {
            for (uint32 Corner = 0; Corner < Cluster.triangle_count * 3; ++Corner)
            {
                const uint8 Local = Triangles[static_cast<int32>(Cluster.triangle_offset + Corner)];
                ClusterIndices.Add(Vertices[static_cast<int32>(Cluster.vertex_offset + Local)]);
            }
            OutCounts.Add(Cluster.triangle_count * 3);
        }
        return ClusterIndices;
    }

public: // Variables
    /** How many quads the square has along each side */
    static constexpr uint32 Cells = 16;

    /** The most corners one cluster holds */
    static constexpr size_t MaxVertices = 255;

    /** The most triangles one cluster holds */
    static constexpr size_t MaxTriangles = 128;

    /** How high the middle of the bump rises */
    static constexpr float BumpHeight = 0.5f;

    /** Each corner's x, y and z */
    TArray<float> Positions;

    /** Three corners for each triangle */
    TArray<uint32> Indices;
};

TEST_CASE("meshoptimizer cuts a mesh into clusters of at most 128 triangles that keep every triangle")
{
    const FMeshoptimizerTest Square;
    TArray<meshopt_Meshlet> Clusters;
    TArray<uint32> Vertices;
    TArray<uint8> Triangles;
    Square.BuildClusters(Clusters, Vertices, Triangles);
    CHECK(static_cast<size_t>(Clusters.Num()) >= Square.GetIndexCount() / 3 / FMeshoptimizerTest::MaxTriangles);
    size_t TriangleCount = 0;
    for (const meshopt_Meshlet& Cluster : Clusters)
    {
        CHECK(Cluster.triangle_count <= FMeshoptimizerTest::MaxTriangles);
        CHECK(Cluster.vertex_count <= FMeshoptimizerTest::MaxVertices);
        TriangleCount += Cluster.triangle_count;
    }
    CHECK(TriangleCount == Square.GetIndexCount() / 3);
}

TEST_CASE("meshoptimizer cuts and groups clusters the same way every time")
{
    const FMeshoptimizerTest Square;
    TArray<meshopt_Meshlet> FirstClusters;
    TArray<uint32> FirstVertices;
    TArray<uint8> FirstTriangles;
    Square.BuildClusters(FirstClusters, FirstVertices, FirstTriangles);
    TArray<meshopt_Meshlet> SecondClusters;
    TArray<uint32> SecondVertices;
    TArray<uint8> SecondTriangles;
    Square.BuildClusters(SecondClusters, SecondVertices, SecondTriangles);
    REQUIRE(FirstClusters.Num() == SecondClusters.Num());
    for (int32 Cluster = 0; Cluster < FirstClusters.Num(); ++Cluster)
    {
        CHECK(FirstClusters[Cluster].vertex_offset == SecondClusters[Cluster].vertex_offset);
        CHECK(FirstClusters[Cluster].triangle_offset == SecondClusters[Cluster].triangle_offset);
        CHECK(FirstClusters[Cluster].vertex_count == SecondClusters[Cluster].vertex_count);
        CHECK(FirstClusters[Cluster].triangle_count == SecondClusters[Cluster].triangle_count);
    }
    CHECK(FirstVertices == SecondVertices);
    CHECK(FirstTriangles == SecondTriangles);

    // Groups of two clusters, twice
    TArray<uint32> Counts;
    const TArray<uint32> ClusterIndices =
        FMeshoptimizerTest::GetClusterIndices(FirstClusters, FirstVertices, FirstTriangles, Counts);
    TArray<uint32> FirstGroups;
    TArray<uint32> SecondGroups;
    FirstGroups.SetNum(FirstClusters.Num());
    SecondGroups.SetNum(FirstClusters.Num());
    const size_t FirstCount = meshopt_partitionClusters(FirstGroups.GetData(), ClusterIndices.GetData(),
        static_cast<size_t>(ClusterIndices.Num()), Counts.GetData(), static_cast<size_t>(Counts.Num()),
        Square.Positions.GetData(), Square.GetVertexCount(), sizeof(float) * 3, 2);
    const size_t SecondCount = meshopt_partitionClusters(SecondGroups.GetData(), ClusterIndices.GetData(),
        static_cast<size_t>(ClusterIndices.Num()), Counts.GetData(), static_cast<size_t>(Counts.Num()),
        Square.Positions.GetData(), Square.GetVertexCount(), sizeof(float) * 3, 2);
    CHECK(FirstCount > 0);
    CHECK(FirstCount == SecondCount);
    CHECK(FirstGroups == SecondGroups);
}

TEST_CASE("meshoptimizer simplifies a mesh to half its triangles or fewer, every border corner kept")
{
    const FMeshoptimizerTest Square;
    const size_t IndexCount = Square.GetIndexCount();
    TArray<uint32> Simplified;
    Simplified.SetNum(Square.Indices.Num());
    float Error = 0.0f;
    static constexpr float MaxError = 0.05f;
    const size_t Count = meshopt_simplify(Simplified.GetData(), Square.Indices.GetData(), IndexCount,
        Square.Positions.GetData(), Square.GetVertexCount(), sizeof(float) * 3, IndexCount / 2, MaxError,
        meshopt_SimplifyLockBorder, &Error);
    CHECK(Count > 0);
    CHECK(Count <= IndexCount / 2);
    CHECK(Count % 3 == 0);
    CHECK(Error > 0.0f);
    CHECK(Error <= MaxError);

    // Every one of the edge's 64 corners is still used by a triangle
    Simplified.SetNum(static_cast<int32>(Count));
    uint32 BorderCorners = 0;
    for (uint32 Index = 0; Index < static_cast<uint32>(Square.GetVertexCount()); ++Index)
    {
        if (FMeshoptimizerTest::IsBorder(Index))
        {
            ++BorderCorners;
            CHECK(Simplified.Contains(Index));
        }
    }
    CHECK(BorderCorners == FMeshoptimizerTest::Cells * 4);
}
