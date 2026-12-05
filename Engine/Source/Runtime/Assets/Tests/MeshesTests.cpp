#include "AssetsTestHelpers.h"
#include "Math/MRandomStream.h"
#include "Meshes/Library/FMeshes.h"

#include <cfloat>

// A slow, plain answer to compare the tree of boxes with
class FMeshesTest final
{
public: // Functions
    FMeshesTest() = delete;

    /** How far along the line it meets the nearest triangle of Data, trying every one; unset when it meets none */
    [[nodiscard]] static TOptional<float> RaycastEvery(const FMeshData& Data, const FVector& Start, const FVector& Direction)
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
            if (FMath::Abs(Determinant) < 1.0e-9f)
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
                Best = FMath::Min(Best, T);
            }
        }
        if (Best == FLT_MAX)
        {
            return {};
        }
        return Best;
    }
};

TEST_CASE("A line meets the same nearest triangle through the tree of boxes as by trying every triangle")
{
    // A thousand small triangles scattered in a box 2 m wide
    MRandomStream Random(7);
    FMeshData Mesh;
    for (int32 Triangle = 0; Triangle < 1000; ++Triangle)
    {
        const FVector Center{Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f)};
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            Mesh.Vertices.Add({.Position = Center + FVector{Random.FloatInRange(-10.0f, 10.0f), Random.FloatInRange(-10.0f, 10.0f), Random.FloatInRange(-10.0f, 10.0f)}});
            Mesh.Indices.Add(static_cast<uint32>(Mesh.Vertices.Num() - 1));
        }
    }
    Mesh.Sections.Add({.IndexCount = static_cast<uint32>(Mesh.Indices.Num())});
    FMeshes::Finish(Mesh);
    REQUIRE_FALSE(Mesh.BvhNodes.IsEmpty());
    CHECK(Mesh.BvhTriangles.Num() == 1000);
    CHECK(Mesh.BoundsMin.X < -100.0f);
    CHECK(Mesh.BoundsMax.Z > 100.0f);

    // Lines from outside toward points inside; most meet a triangle, some miss
    int32 Hits = 0;
    for (int32 Line = 0; Line < 500; ++Line)
    {
        const FVector Start{Random.FloatInRange(-300.0f, 300.0f), Random.FloatInRange(-300.0f, 300.0f), 300.0f};
        const FVector Toward{Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f)};
        const FVector Direction = (Toward - Start).GetSafeNormal();
        const TOptional<float> Fast = FMeshes::Raycast(Mesh, Start, Direction, FLT_MAX);
        const TOptional<float> Slow = FMeshesTest::RaycastEvery(Mesh, Start, Direction);
        REQUIRE(Fast.IsSet() == Slow.IsSet());
        if (Fast.IsSet())
        {
            CHECK(Fast.GetValue() == doctest::Approx(Slow.GetValue()).epsilon(1.0e-4));
            ++Hits;
        }
    }
    CHECK(Hits > 100);

    // Not past the farthest distance asked for
    const TOptional<float> Near = FMeshes::Raycast(Mesh, {0.0f, 0.0f, 300.0f}, {0.0f, 0.0f, -1.0f}, 1.0f);
    CHECK_FALSE(Near.IsSet());
}

TEST_CASE("Only the full mesh is hit and makes the hull; simpler levels are left out")
{
    // A triangle at X = 10 for the full mesh, and one at X = 5 for a simpler level
    FMeshData Mesh;
    Mesh.Vertices = {{.Position = {10.0f, -5.0f, -5.0f}}, {.Position = {10.0f, 5.0f, -5.0f}}, {.Position = {10.0f, 0.0f, 5.0f}},
        {.Position = {5.0f, -5.0f, -5.0f}}, {.Position = {5.0f, 5.0f, -5.0f}}, {.Position = {5.0f, 0.0f, 5.0f}}};
    Mesh.Indices = {0, 1, 2, 3, 4, 5};
    Mesh.Sections = {{.FirstIndex = 0, .IndexCount = 3}, {.FirstIndex = 3, .IndexCount = 3, .Lod = 1}};
    FMeshes::Finish(Mesh);
    const TOptional<float> Hit = FMeshes::Raycast(Mesh, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 100.0f);
    REQUIRE(Hit.IsSet());
    CHECK(Hit.GetValue() == doctest::Approx(10.0f));
    CHECK(FMeshes::GetFullMeshPoints(Mesh).Num() == 3);
    CHECK(Mesh.BoundsMin.X == doctest::Approx(10.0f));

    // A mesh without its tree of boxes is not hit
    FMeshData Unfinished = Mesh;
    Unfinished.BvhNodes.Clear();
    CHECK_FALSE(FMeshes::Raycast(Unfinished, {0.0f, 0.0f, 0.0f}, {1.0f, 0.0f, 0.0f}, 100.0f).IsSet());
}

TEST_CASE("A node's place adds up the places of the nodes above it")
{
    FMeshData Mesh;
    FTransform Body;
    Body.Location = {0.0f, 0.0f, 100.0f};
    Body.Rotation = FQuat::FromAxisAngle(FVector::Up(), FMath::Pi * 0.5f);
    FTransform Hitch;
    Hitch.Location = {-50.0f, 0.0f, 0.0f};
    Mesh.Nodes = {{.Name = "Body", .Transform = Body}, {.Name = "Hitch", .Parent = 0, .Transform = Hitch, .bSocket = true}};
    const FTransform Placed = FMeshes::GetNodeTransform(Mesh, FMeshes::FindNode(Mesh, "Hitch"));
    CHECK(Placed.Location.Equals(Body.TransformPosition(Hitch.Location), 0.001f));
    CHECK(FMeshes::GetNodeTransform(Mesh, -1).Location.Equals(FVector::Zero()));
}
