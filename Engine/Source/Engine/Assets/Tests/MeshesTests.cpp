#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "AssetsTestHelpers.h"
#include "Core/Math/Types/FRandomStream.h"

#include <cfloat>

// A slow, plain answer to compare the tree of boxes with, and quick pieces of test meshes
class LMeshesTestLibrary final
{
public: // Functions
    LMeshesTestLibrary() = delete;

    /** How far Point is from the nearest point of the line from A to B */
    [[nodiscard]] static float GetSegmentDistance(const FVector& Point, const FVector& A, const FVector& B)
    {
        const FVector Along = B - A;
        const float LengthSquared = Along.LengthSquared();
        const float Share =
            LengthSquared > 0.0f ? LMathLibrary::Clamp(FVector::DotProduct(Point - A, Along) / LengthSquared, 0.0f, 1.0f) : 0.0f;
        return (A + Along * Share - Point).Length();
    }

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

TEST_CASE("A line meets a box where it enters it, at 0 from inside, and misses one beside or behind it")
{
    const FVector Start = FVector(-1000.0f, 0.0f, 0.0f);
    const FVector Inverse = LMeshesLibrary::GetInverse(FVector(1.0f, 0.0f, 0.0f));
    const TOptional<float> Enter =
        LMeshesLibrary::IntersectBox(Start, Inverse, FVector(-50.0f, -50.0f, -50.0f), FVector(50.0f, 50.0f, 50.0f), FLT_MAX);
    REQUIRE(Enter.IsSet());
    CHECK(Enter.GetValue() == doctest::Approx(950.0f).epsilon(0.0001));
    CHECK_FALSE(
        LMeshesLibrary::IntersectBox(Start, Inverse, FVector(-50.0f, 60.0f, -50.0f), FVector(50.0f, 160.0f, 50.0f), FLT_MAX).IsSet());
    CHECK_FALSE(
        LMeshesLibrary::IntersectBox(Start, Inverse, FVector(-1500.0f, -50.0f, -50.0f), FVector(-1100.0f, 50.0f, 50.0f), FLT_MAX).IsSet());
    CHECK_FALSE(LMeshesLibrary::IntersectBox(Start, Inverse, FVector(-50.0f, -50.0f, -50.0f), FVector(50.0f, 50.0f, 50.0f), 900.0f).IsSet());
    const TOptional<float> Inside =
        LMeshesLibrary::IntersectBox(FVector::Zero(), Inverse, FVector(-50.0f, -50.0f, -50.0f), FVector(50.0f, 50.0f, 50.0f), FLT_MAX);
    REQUIRE(Inside.IsSet());
    CHECK(Inside.GetValue() == doctest::Approx(0.0f));
}

TEST_CASE("Only the full mesh is hit and makes the hull; triangles in no section, as of simpler clusters, are left out")
{
    // A triangle at X = 10 for the full mesh, and the same one at X = 5 in no section
    FMeshData Mesh;
    Mesh.Vertices = {LMeshesTestLibrary::MakeVertex(FVector(10.0f, -5.0f, -5.0f)), LMeshesTestLibrary::MakeVertex(FVector(10.0f, 5.0f, -5.0f)),
        LMeshesTestLibrary::MakeVertex(FVector(10.0f, 0.0f, 5.0f)), LMeshesTestLibrary::MakeVertex(FVector(5.0f, -5.0f, -5.0f)),
        LMeshesTestLibrary::MakeVertex(FVector(5.0f, 5.0f, -5.0f)), LMeshesTestLibrary::MakeVertex(FVector(5.0f, 0.0f, 5.0f))};
    Mesh.Indices = {0, 1, 2, 3, 4, 5};
    Mesh.Sections = {LMeshesTestLibrary::MakeSection(0, 3)};
    LMeshesLibrary::Finish(Mesh);
    const TOptional<float> Hit = LMeshesLibrary::Raycast(Mesh, FVector(0.0f, 0.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), 100.0f);
    REQUIRE(Hit.IsSet());
    CHECK(Hit.GetValue() == doctest::Approx(10.0f));
    CHECK(LMeshesLibrary::GetFullMeshPoints(Mesh).Num() == 3);
    CHECK(LMeshesLibrary::GetFullTriangles(Mesh).Num() == 1);
    CHECK(Mesh.BoundsMin.X == doctest::Approx(10.0f));

    // A mesh without its tree of boxes is not hit
    FMeshData Unfinished = Mesh;
    Unfinished.BvhNodes.Clear();
    CHECK_FALSE(LMeshesLibrary::Raycast(Unfinished, FVector(0.0f, 0.0f, 0.0f), FVector(1.0f, 0.0f, 0.0f), 100.0f).IsSet());
}

TEST_CASE("A run of triangles without any, or past the end of the indices, has none to draw")
{
    FMeshData Mesh;
    Mesh.Vertices = {LMeshesTestLibrary::MakeVertex(FVector(0.0f, 0.0f, 0.0f)), LMeshesTestLibrary::MakeVertex(FVector(1.0f, 0.0f, 0.0f)),
        LMeshesTestLibrary::MakeVertex(FVector(0.0f, 1.0f, 0.0f))};
    Mesh.Indices = {0, 1, 2, 0, 1, 2};
    Mesh.Sections = {LMeshesTestLibrary::MakeSection(0, 3), LMeshesTestLibrary::MakeSection(3, 0), LMeshesTestLibrary::MakeSection(3, 6)};
    CHECK(LMeshesLibrary::HasTriangles(Mesh, Mesh.Sections[0]));
    CHECK_FALSE(LMeshesLibrary::HasTriangles(Mesh, Mesh.Sections[1]));
    CHECK_FALSE(LMeshesLibrary::HasTriangles(Mesh, Mesh.Sections[2]));
}

TEST_CASE("A node's place adds up the places of the nodes above it")
{
    FMeshData Mesh;
    FTransform Body;
    Body.Location = FVector(0.0f, 0.0f, 100.0f);
    Body.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Pi * 0.5f);
    FTransform Hitch;
    Hitch.Location = FVector(-50.0f, 0.0f, 0.0f);
    FMeshNode BodyNode;
    BodyNode.Name = "Body";
    BodyNode.Transform = Body;
    FMeshNode HitchNode;
    HitchNode.Name = "Hitch";
    HitchNode.Parent = 0;
    HitchNode.Transform = Hitch;
    HitchNode.bSocket = true;
    Mesh.Nodes = {BodyNode, HitchNode};
    const FTransform Placed = LMeshesLibrary::GetNodeTransform(Mesh, LMeshesLibrary::FindNode(Mesh, "Hitch"));
    CHECK(Placed.Location.Equals(Body.TransformPosition(Hitch.Location), 0.001f));
    CHECK(LMeshesLibrary::GetNodeTransform(Mesh, -1).Location.Equals(FVector::Zero()));
}

TEST_CASE("The nearest point of a triangle lies on the corner, edge or face nearest to the point")
{
    const FVector A = FVector(0.0f, 0.0f, 0.0f);
    const FVector B = FVector(10.0f, 0.0f, 0.0f);
    const FVector C = FVector(0.0f, 10.0f, 0.0f);
    const auto Closest = [&](const FVector& Point)
    {
        return LMeshesLibrary::GetClosestOnTriangle(Point, A, B, C);
    };

    // Past each corner
    CHECK(Closest(FVector(-5.0f, -5.0f, 3.0f)).Equals(A));
    CHECK(Closest(FVector(15.0f, -2.0f, 3.0f)).Equals(B));
    CHECK(Closest(FVector(-2.0f, 15.0f, 3.0f)).Equals(C));

    // Beside each edge
    CHECK(Closest(FVector(4.0f, -5.0f, 3.0f)).Equals(FVector(4.0f, 0.0f, 0.0f)));
    CHECK(Closest(FVector(-5.0f, 4.0f, 3.0f)).Equals(FVector(0.0f, 4.0f, 0.0f)));
    CHECK(Closest(FVector(8.0f, 8.0f, 3.0f)).Equals(FVector(5.0f, 5.0f, 0.0f)));

    // Above the face
    CHECK(Closest(FVector(2.0f, 3.0f, 7.0f)).Equals(FVector(2.0f, 3.0f, 0.0f)));

    // A zero-area triangle is a line, so its nearest point is on its edges
    FRandomStream Random(11);
    int32 Far = 0;
    for (int32 Trial = 0; Trial < 2000; ++Trial)
    {
        const FVector Start = FVector(Random.FloatInRange(-50.0f, 50.0f), Random.FloatInRange(-50.0f, 50.0f), 0.0f);
        const FVector Along = FVector(Random.FloatInRange(-1.0f, 1.0f), Random.FloatInRange(-1.0f, 1.0f), 0.5f);
        const FVector First = Start + Along * Random.FloatInRange(-40.0f, 40.0f);
        const FVector Second = Start + Along * Random.FloatInRange(-40.0f, 40.0f);
        const FVector Third = Start + Along * Random.FloatInRange(-40.0f, 40.0f);
        const FVector Point = FVector(Random.FloatInRange(-100.0f, 100.0f), Random.FloatInRange(-100.0f, 100.0f),
            Random.FloatInRange(-100.0f, 100.0f));
        const float Nearest = LMathLibrary::Min(LMathLibrary::Min(LMeshesTestLibrary::GetSegmentDistance(Point, First, Second),
                                             LMeshesTestLibrary::GetSegmentDistance(Point, First, Third)),
            LMeshesTestLibrary::GetSegmentDistance(Point, Second, Third));
        const float Found = (LMeshesLibrary::GetClosestOnTriangle(Point, First, Second, Third) - Point).Length();
        Far += Found > Nearest + 0.01f ? 1 : 0;
    }
    CHECK(Far == 0);
}

TEST_CASE("A ball made in code stands on the origin, round and facing outward")
{
    const FMeshData Ball = LMeshesLibrary::MakeBall(50.0f);
    CHECK((Ball.BoundsMin - FVector(-50.0f, -50.0f, 0.0f)).Length() < 0.01f);
    CHECK((Ball.BoundsMax - FVector(50.0f, 50.0f, 100.0f)).Length() < 0.01f);
    CHECK(LMeshImportTestLibrary::FacesItsNormals(Ball));
    for (const FMeshVertex& Corner : Ball.Vertices)
    {
        CHECK((Corner.Position - FVector::Up() * 50.0f - Corner.Normal * 50.0f).Length() < 0.01f);
    }
    const TOptional<float> Hit = LMeshesLibrary::Raycast(Ball, FVector(-200.0f, 0.0f, 50.0f), FVector::Forward(), 1000.0f);
    REQUIRE(Hit.IsSet());
    CHECK(*Hit == doctest::Approx(150.0f).epsilon(0.001));
}

TEST_CASE("The other shapes made in code face outward and stand on the origin")
{
    const FMeshData Box = LMeshesLibrary::MakeBox(100.0f);
    const FMeshData Plane = LMeshesLibrary::MakePlane(100.0f);
    const FMeshData Cylinder = LMeshesLibrary::MakeCylinder(50.0f, 100.0f);
    CHECK(LMeshImportTestLibrary::FacesItsNormals(Box));
    CHECK(LMeshImportTestLibrary::FacesItsNormals(Plane));
    CHECK(LMeshImportTestLibrary::FacesItsNormals(Cylinder));
    for (const FMeshData* Shape : {&Box, &Cylinder})
    {
        CHECK((Shape->BoundsMin - FVector(-50.0f, -50.0f, 0.0f)).Length() < 0.1f);
        CHECK((Shape->BoundsMax - FVector(50.0f, 50.0f, 100.0f)).Length() < 0.1f);
    }
    CHECK(Plane.BoundsMax.Z == 0.0f);
    CHECK(Box.Indices.Num() == 36);
    CHECK(Plane.Indices.Num() == 6);
}
