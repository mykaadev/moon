#include "Containers/TArray.h"

#include <doctest/doctest.h>
#include <meshoptimizer.h>

// A flat square of Cells by Cells quads, two triangles each, one unit apart
class FMeshoptimizerTest final
{
public: // Functions
    FMeshoptimizerTest()
    {
        for (uint32 Y = 0; Y <= Cells; ++Y)
        {
            for (uint32 X = 0; X <= Cells; ++X)
            {
                Positions.Add(static_cast<float>(X));
                Positions.Add(static_cast<float>(Y));
                Positions.Add(0.0f);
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

public: // Variables
    /** How many quads the square has along each side */
    static constexpr uint32 Cells = 16;

    /** Each corner's x, y and z */
    TArray<float> Positions;

    /** Three corners for each triangle */
    TArray<uint32> Indices;
};

TEST_CASE("meshoptimizer cuts a mesh into clusters of at most 128 triangles that keep every triangle")
{
    const FMeshoptimizerTest Square;
    static constexpr size_t MaxVertices = 255;
    static constexpr size_t MaxTriangles = 128;
    const size_t IndexCount = static_cast<size_t>(Square.Indices.Num());
    const size_t VertexCount = static_cast<size_t>(Square.Positions.Num() / 3);
    const size_t Bound = meshopt_buildMeshletsBound(IndexCount, MaxVertices, MaxTriangles);
    TArray<meshopt_Meshlet> Clusters;
    TArray<uint32> ClusterVertices;
    TArray<uint8> ClusterTriangles;
    Clusters.SetNum(static_cast<int32>(Bound));
    ClusterVertices.SetNum(static_cast<int32>(IndexCount));
    ClusterTriangles.SetNum(static_cast<int32>(IndexCount));
    const size_t Count = meshopt_buildMeshlets(Clusters.GetData(), ClusterVertices.GetData(), ClusterTriangles.GetData(),
        Square.Indices.GetData(), IndexCount, Square.Positions.GetData(), VertexCount, sizeof(float) * 3, MaxVertices, MaxTriangles,
        0.0f);
    CHECK(Count >= IndexCount / 3 / MaxTriangles);
    size_t Triangles = 0;
    for (size_t Cluster = 0; Cluster < Count; ++Cluster)
    {
        CHECK(Clusters[static_cast<int32>(Cluster)].triangle_count <= MaxTriangles);
        Triangles += Clusters[static_cast<int32>(Cluster)].triangle_count;
    }
    CHECK(Triangles == IndexCount / 3);
}

TEST_CASE("meshoptimizer simplifies a mesh to half its triangles or fewer, its border kept")
{
    const FMeshoptimizerTest Square;
    const size_t IndexCount = static_cast<size_t>(Square.Indices.Num());
    TArray<uint32> Simplified;
    Simplified.SetNum(Square.Indices.Num());
    float Error = 0.0f;
    const size_t Count = meshopt_simplify(Simplified.GetData(), Square.Indices.GetData(), IndexCount, Square.Positions.GetData(),
        static_cast<size_t>(Square.Positions.Num() / 3), sizeof(float) * 3, IndexCount / 2, 0.01f, meshopt_SimplifyLockBorder,
        &Error);
    CHECK(Count > 0);
    CHECK(Count <= IndexCount / 2);
    CHECK(Count % 3 == 0);
    CHECK(Error <= 0.01f);
}
