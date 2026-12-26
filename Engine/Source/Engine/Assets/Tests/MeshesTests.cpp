#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "AssetsTestHelpers.h"
#include "Core/Math/Types/FRandomStream.h"

#include <cfloat>

// A slow, plain answer to compare the tree of boxes with, and quick pieces of test meshes
class LMeshesTestLibrary final
{
public: // Functions
    LMeshesTestLibrary() = delete;

    /** How far the line meets the nearest triangle of Data; unset when none */
    [[nodiscard]] static TOptional<float> RaycastEvery(
        const FMeshData& Data, const FVector& Start, const FVector& Direction)
    {
        float Best = FLT_MAX;
        for (int32 Index = 0; Index + 2 < Data.Indices.Num(); Index += 3)
        {
            const FVector A = Data.Vertices[static_cast<int32>(Data.Indices[Index])].Position;
            const FVector B = Data.Vertices[static_cast<int32>(Data.Indices[Index + 1])].Position;
            const FVector C = Data.Vertices[static_cast<int32>(Data.Indices[Index + 2])].Position;

            // Solves Start + Direction * T = A + (B - A) * U + (C - A) * V by Cramer's rule
            const FVector EdgeB = B - A;
            const FVector EdgeC = C - A;
            const FVector Across = FVector::CrossProduct(Direction, EdgeC);
            const float Determinant = FVector::DotProduct(EdgeB, Across);
            if (LMathLibrary::Abs(Determinant) < 1.0e-9f)
            {
                continue;
            }
            const FVector Offset = Start - A;
            const FVector Up = FVector::CrossProduct(Offset, EdgeB);
            const float U = FVector::DotProduct(Offset, Across) / Determinant;
            const float V = FVector::DotProduct(Direction, Up) / Determinant;
            const float T = FVector::DotProduct(EdgeC, Up) / Determinant;
            if (T >= 0.0f && U >= 0.0f && V >= 0.0f && U + V <= 1.0f)
            {
                Best = LMathLibrary::Min(Best, T);
            }
        }
        if (Best == FLT_MAX)
        {
            return {};
        }
        return Best;
    }

    /** A corner at Position whose surface faces Normal */
    [[nodiscard]] static FMeshVertex MakeVertex(const FVector& Position, const FVector& Normal = FVector())
    {
        FMeshVertex Vertex;
        Vertex.Position = Position;
        Vertex.Normal = Normal;
        return Vertex;
    }

    /** A run of IndexCount indices from FirstIndex, in the part Part */
    [[nodiscard]] static FMeshSection MakeSection(uint32 FirstIndex, uint32 IndexCount, int32 Part = -1)
    {
        FMeshSection Section;
        Section.FirstIndex = FirstIndex;
        Section.IndexCount = IndexCount;
        Section.Part = Part;
        return Section;
    }
};

TEST_CASE("A line meets the same nearest triangle through the tree of boxes as by trying every triangle")
{
    // A thousand small triangles scattered in a box 2 m wide
    FRandomStream Random(7);
    FMeshData Mesh;
    for (int32 Triangle = 0; Triangle < 1000; ++Triangle)
    {
        const FVector Center = FVector(Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f),
            Random.FloatInRange(-100.0f, 100.0f));
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            Mesh.Vertices.Add(LMeshesTestLibrary::MakeVertex(Center
                + FVector(Random.FloatInRange(-10.0f, 10.0f), Random.FloatInRange(-10.0f, 10.0f),
                    Random.FloatInRange(-10.0f, 10.0f))));
            Mesh.Indices.Add(static_cast<uint32>(Mesh.Vertices.Num() - 1));
        }
    }
    Mesh.Sections.Add(LMeshesTestLibrary::MakeSection(0, static_cast<uint32>(Mesh.Indices.Num())));
    LMeshesLibrary::Finish(Mesh);
    REQUIRE_FALSE(Mesh.BvhNodes.IsEmpty());
    CHECK(Mesh.BvhTriangles.Num() == 1000);
    CHECK(Mesh.BoundsMin.X < -100.0f);
    CHECK(Mesh.BoundsMax.Z > 100.0f);

    // Lines from outside toward points inside; most meet a triangle, some miss
    int32 Hits = 0;
    for (int32 Line = 0; Line < 500; ++Line)
    {
        const FVector Start = FVector(Random.FloatInRange(-300.0f, 300.0f), Random.FloatInRange(-300.0f, 300.0f), 300.0f);
        const FVector Toward = FVector(Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f),
            Random.FloatInRange(-100.0f, 100.0f));
        const FVector Direction = (Toward - Start).GetSafeNormal();
        const TOptional<float> Fast = LMeshesLibrary::Raycast(Mesh, Start, Direction, FLT_MAX);
        const TOptional<float> Slow = LMeshesTestLibrary::RaycastEvery(Mesh, Start, Direction);
        REQUIRE(Fast.IsSet() == Slow.IsSet());
        if (Fast.IsSet())
        {
            CHECK(Fast.GetValue() == doctest::Approx(Slow.GetValue()).epsilon(1.0e-4));
            ++Hits;
        }
    }
    CHECK(Hits > 100);

    // Not past the farthest distance asked for
    const TOptional<float> Near = LMeshesLibrary::Raycast(Mesh, FVector(0.0f, 0.0f, 300.0f), FVector(0.0f, 0.0f, -1.0f), 1.0f);
    CHECK_FALSE(Near.IsSet());

    // Straight down, as the flat views look, where two parts of the direction are 0
    int32 DownHits = 0;
    for (int32 Line = 0; Line < 200; ++Line)
    {
        const FVector Start = FVector(Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f), 300.0f);
        const TOptional<float> Fast = LMeshesLibrary::Raycast(Mesh, Start, FVector(0.0f, 0.0f, -1.0f), FLT_MAX);
        const TOptional<float> Slow = LMeshesTestLibrary::RaycastEvery(Mesh, Start, FVector(0.0f, 0.0f, -1.0f));
        REQUIRE(Fast.IsSet() == Slow.IsSet());
        if (Fast.IsSet())
        {
            CHECK(Fast.GetValue() == doctest::Approx(Slow.GetValue()).epsilon(1.0e-4));
            ++DownHits;
        }
    }
    CHECK(DownHits > 20);
}
