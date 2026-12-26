#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"

#include <doctest/doctest.h>

// Meshes and checks shared by the tests of levels of clusters
class FClusterLevelTest final
{
public: // Functions
    /** A closed ring with lumps, Around by Across squares, with a seam where its texture starts again */
    [[nodiscard]] static FMeshData MakeRing(int32 Around, int32 Across, int32 SectionCount = 1)
    {
        FMeshData Ring;
        for (int32 Index = 0; Index < (Around + 1) * (Across + 1); ++Index)
        {
            const int32 X = Index % (Around + 1);
            const int32 Y = Index / (Around + 1);
            const float Turn = 2.0f * LMathLibrary::Pi * static_cast<float>(X % Around) / static_cast<float>(Around);
            const float Roll = 2.0f * LMathLibrary::Pi * static_cast<float>(Y % Across) / static_cast<float>(Across);
            const float Thick = 100.0f + 8.0f * LMathLibrary::Sin(Turn * 7.0f) * LMathLibrary::Cos(Roll * 3.0f);
            const FVector Out(LMathLibrary::Cos(Turn), LMathLibrary::Sin(Turn), 0.0f);
            FMeshVertex Vertex;
            Vertex.Normal = Out * LMathLibrary::Cos(Roll) + FVector::Up() * LMathLibrary::Sin(Roll);
            Vertex.Position = Out * 300.0f + Vertex.Normal * Thick;
            Vertex.TextureCoordinate = FVector2(static_cast<float>(X) / static_cast<float>(Around),
                static_cast<float>(Y) / static_cast<float>(Across));
            Ring.Vertices.Add(Vertex);
        }
        for (int32 Part = 0; Part < SectionCount; ++Part)
        {
            FMeshSection Section;
            Section.Material = Part;
            Section.FirstIndex = static_cast<uint32>(Ring.Indices.Num());
            for (int32 Index = 0; Index < Around * Across; ++Index)
            {
                const int32 X = Index % Around;
                if (X * SectionCount / Around != Part)
                {
                    continue;
                }
                const uint32 At = static_cast<uint32>(Index / Around * (Around + 1) + X);
                const uint32 Next = At + static_cast<uint32>(Around + 1);
                Ring.Indices.Append({At, Next, At + 1, Next + 1, At + 1, Next});
            }
            Section.IndexCount = static_cast<uint32>(Ring.Indices.Num()) - Section.FirstIndex;
            Ring.Sections.Add(Section);
            Ring.Materials.Add(FMeshMaterial());
        }
        LMeshesLibrary::Finish(Ring);
        return Ring;
    }

    /** The triangles that View shows of Data, as three corners each */
    [[nodiscard]] static TArray<uint32> GetShown(const FMeshData& Data, const FDetailView& View)
    {
        TArray<uint32> Shown;
        for (int32 Index = 0; Index < Data.Clusters.Num(); ++Index)
        {
            if (LMeshDetailLibrary::IsClusterShown(Data, Index, View))
            {
                const FMeshCluster& Cluster = Data.Clusters[Index];
                Shown.Append(&Data.Indices[Cluster.FirstTriangle * 3], Cluster.TriangleCount * 3);
            }
        }
        return Shown;
    }

    /** How many edges of the triangles Shown have no other triangle beside them: 0 for a surface without a gap */
    [[nodiscard]] static int32 CountOpenEdges(const FMeshData& Data, TArrayView<const uint32> Shown)
    {
        TMap<uint64, int32> Edges;
        const TArray<uint32> Places = LMeshClustersLibrary::GetPlaces(Data);
        for (int32 Corner = 0; Corner < Shown.Num(); ++Corner)
        {
            const uint32 From = Places[static_cast<int32>(Shown[Corner])];
            const uint32 To = Places[static_cast<int32>(Shown[Corner % 3 == 2 ? Corner - 2 : Corner + 1])];
            const uint64 Key = (static_cast<uint64>(LMathLibrary::Min(From, To)) << 32) | LMathLibrary::Max(From, To);
            Edges.FindOrAdd(Key) += From < To ? 1 : -1;
        }
        int32 Open = 0;
        for (const auto& [Key, Balance] : Edges)
        {
            Open += Balance != 0 ? 1 : 0;
        }
        return Open;
    }

    /** The space inside of the triangles Shown, in cubic centimeters */
    [[nodiscard]] static double GetVolume(const FMeshData& Data, TArrayView<const uint32> Shown)
    {
        double Volume = 0.0;
        for (int32 Corner = 0; Corner < Shown.Num(); Corner += 3)
        {
            const FVector& A = Data.Vertices[static_cast<int32>(Shown[Corner])].Position;
            const FVector& B = Data.Vertices[static_cast<int32>(Shown[Corner + 1])].Position;
            const FVector& C = Data.Vertices[static_cast<int32>(Shown[Corner + 2])].Position;
            Volume += static_cast<double>(FVector::DotProduct(A, FVector::CrossProduct(C, B))) / 6.0;
        }
        return Volume;
    }

    /** The farthest that a corner of the full mesh Full lies from the triangles Shown of Data, in centimeters */
    [[nodiscard]] static float GetFarthest(const FMeshData& Data, TArrayView<const uint32> Full, TArrayView<const uint32> Shown)
    {
        float Farthest = 0.0f;
        for (int32 Corner = 0; Corner < Full.Num(); Corner += 17)
        {
            const FVector Point = Data.Vertices[static_cast<int32>(Full[Corner])].Position;
            float Nearest = LMathLibrary::MaxFloat;
            for (int32 At = 0; At < Shown.Num(); At += 3)
            {
                const FVector A = Data.Vertices[static_cast<int32>(Shown[At])].Position;
                const FVector B = Data.Vertices[static_cast<int32>(Shown[At + 1])].Position;
                const FVector C = Data.Vertices[static_cast<int32>(Shown[At + 2])].Position;
                Nearest = LMathLibrary::Min(Nearest, (GetNearestPoint(Point, A, B, C) - Point).Length());
            }
            Farthest = LMathLibrary::Max(Farthest, Nearest);
        }
        return Farthest;
    }

    /** The point of the triangle A, B, C that is nearest to Point */
    [[nodiscard]] static FVector GetNearestPoint(const FVector& Point, const FVector& A, const FVector& B, const FVector& C)
    {
        const FVector Normal = FVector::CrossProduct(B - A, C - A);
        const float Area = Normal.LengthSquared();
        const float U = FVector::DotProduct(FVector::CrossProduct(C - B, Point - B), Normal);
        const float V = FVector::DotProduct(FVector::CrossProduct(A - C, Point - C), Normal);
        const float W = Area - U - V;
        if (Area > 0.0f && U >= 0.0f && V >= 0.0f && W >= 0.0f)
        {
            return (A * U + B * V + C * W) / Area;
        }
        FVector Best = A;
        const FVector Ends[4] = {A, B, C, A};
        for (int32 Side = 0; Side < 3; ++Side)
        {
            const FVector Along = Ends[Side + 1] - Ends[Side];
            const float Share = LMathLibrary::Clamp(FVector::DotProduct(Point - Ends[Side], Along) / LMathLibrary::Max(Along.LengthSquared(), 1.0e-12f), 0.0f, 1.0f);
            const FVector Near = Ends[Side] + Along * Share;
            Best = (Near - Point).LengthSquared() < (Best - Point).LengthSquared() ? Near : Best;
        }
        return Best;
    }

    /** The views to test Mesh from: errors from none to all, everywhere the same and growing from eyes around it */
    [[nodiscard]] static TArray<FDetailView> MakeViews()
    {
        TArray<FDetailView> Views;
        for (float Error = 0.0f; Error < 2000.0f; Error = Error * 1.3f + 0.01f)
        {
            Views.Add(FDetailView::Orthographic(1.0f, Error));
            const float Turn = Error * 12.9898f;
            const FVector Side(LMathLibrary::Cos(Turn), LMathLibrary::Sin(Turn), 0.3f * LMathLibrary::Sin(Turn * 3.0f));
            Views.Add(FDetailView::Perspective(Side * 420.0f, Error * 0.002f, 1.0f));
            Views.Add(FDetailView::Perspective(Side * 1500.0f, Error * 0.002f, 1.0f));
        }
        return Views;
    }
};

TEST_CASE("Any view shows every part of a surface once, without a gap between levels")
{
    for (const int32 SectionCount : {1, 3})
    {
        FMeshData Ring = FClusterLevelTest::MakeRing(192, 96, SectionCount);
        const double Volume = FClusterLevelTest::GetVolume(Ring, Ring.Indices);
        const uint32 Corners = static_cast<uint32>(Ring.Indices.Num());
        REQUIRE(FClusterLevelTest::CountOpenEdges(Ring, Ring.Indices) == 0);
        LMeshClustersLibrary::Cut(Ring);
        uint32 Least = Corners;
        int32 Mixed = 0;
        for (const FDetailView& View : FClusterLevelTest::MakeViews())
        {
            const TArray<uint32> Shown = FClusterLevelTest::GetShown(Ring, View);
            REQUIRE(FClusterLevelTest::CountOpenEdges(Ring, Shown) == 0);

            // A part shown twice, or by both levels, would count its space twice, and a missing one not at all.
            // Where a view lets the ring stray by much of its thickness, little of its space may be left
            const uint32 Count = static_cast<uint32>(Shown.Num());
            const double Share = FClusterLevelTest::GetVolume(Ring, Shown) / Volume;
            const float Allowed = View.Base + View.PerDistance * 2000.0f;
            CAPTURE(Share);
            CAPTURE(Allowed);
            REQUIRE(Share < 1.1);
            REQUIRE((Share > 0.9 || Allowed > 20.0f));
            Least = LMathLibrary::Min(Least, Count);
            Mixed += Count < Corners && Count > Corners / 100 ? 1 : 0;
        }
        CHECK(Mixed > 20);
        CHECK(Least < Corners / 30);
    }
}

TEST_CASE("The error of clusters is about the distance that they stray from the full mesh")
{
    // A smooth ring, and one with rough skin
    for (const float Bumps : {0.0f, 14.0f})
    {
        FMeshData Ring = FClusterLevelTest::MakeRing(192, 96);
        for (FMeshVertex& Vertex : Ring.Vertices)
        {
            float Height = 0.0f;
            float Size = Bumps;
            FVector Place = Vertex.Position * 0.021f;
            for (int32 Octave = 0; Octave < 5; ++Octave)
            {
                Height += Size * LMathLibrary::Sin(Place.X * 1.1f + Place.Y * 0.7f + static_cast<float>(Octave))
                    * LMathLibrary::Sin(Place.Y * 1.2f - Place.Z * 0.8f);
                Size *= 0.5f;
                Place = Place * 2.03f;
            }
            Vertex.Position += Vertex.Normal * Height;
        }
        const TArray<uint32> Full = Ring.Indices;
        LMeshClustersLibrary::Cut(Ring);
        int32 Before = Full.Num();
        for (const float Error : {5.0f, 10.0f, 40.0f})
        {
            const TArray<uint32> Shown = FClusterLevelTest::GetShown(Ring, FDetailView::Orthographic(1.0f, Error));
            const float Farthest = FClusterLevelTest::GetFarthest(Ring, Full, Shown);
            CAPTURE(Bumps);
            CAPTURE(Error);
            CHECK(Shown.Num() < Before);
            CHECK(Farthest < Error * 1.5f);
            CHECK(Farthest > Error * 0.3f);
            Before = Shown.Num();
        }
    }
}

TEST_CASE("A sheet that lies flat at rest keeps the corners that it needs to bend with its bones")
{
    // The second half follows a bone in the middle, more and more over a short way
    static constexpr int32 Cells = 96;
    const FVector Joint(480.0f, 0.0f, 0.0f);
    FMeshData Sheet;
    for (int32 Place = 0; Place < (Cells + 1) * (Cells + 1); ++Place)
    {
        FMeshVertex Vertex;
        Vertex.Position = FVector(static_cast<float>(Place % (Cells + 1)), static_cast<float>(Place / (Cells + 1)), 0.0f) * 10.0f;
        Vertex.Normal = FVector::Up();
        Sheet.Vertices.Add(Vertex);
        const float Way = LMathLibrary::Clamp((Vertex.Position.X - 380.0f) / 200.0f, 0.0f, 1.0f);
        const float Share = Way * Way * (3.0f - 2.0f * Way);
        FMeshWeights Weights;
        Weights.Bones[0] = Share > 0.5f ? 1 : 0;
        Weights.Bones[1] = Share > 0.5f ? 0 : 1;
        Weights.Weights[0] = static_cast<uint16>(LMathLibrary::Max(Share, 1.0f - Share) * static_cast<float>(FMeshWeights::Whole));
        Weights.Weights[1] = static_cast<uint16>(FMeshWeights::Whole - Weights.Weights[0]);
        Sheet.Weights.Add(Weights);
    }
    FMeshSection Section;
    for (int32 Cell = 0; Cell < Cells * Cells; ++Cell)
    {
        const uint32 At = static_cast<uint32>(Cell / Cells * (Cells + 1) + Cell % Cells);
        const uint32 Next = At + static_cast<uint32>(Cells + 1);
        Sheet.Indices.Append({At, At + 1, Next, Next, At + 1, Next + 1});
    }
    Section.IndexCount = static_cast<uint32>(Sheet.Indices.Num());
    Sheet.Sections.Add(Section);
    Sheet.Materials.Add(FMeshMaterial());
    Sheet.Bones.SetNum(2);
    Sheet.Bones[1].InverseBind.M[3][0] = -Joint.X;
    LMeshesLibrary::Finish(Sheet);
    const TArray<uint32> Full = Sheet.Indices;
    LMeshClustersLibrary::Cut(Sheet);
    const TArray<uint32> Shown = FClusterLevelTest::GetShown(Sheet, FDetailView::Orthographic(1.0f, 4.0f));
    CHECK(Shown.Num() < Full.Num() / 8);

    // The bone turns by one radian
    for (int32 Corner = 0; Corner < Sheet.Vertices.Num(); ++Corner)
    {
        const FMeshWeights& Weights = Sheet.Weights[Corner];
        const float Share = static_cast<float>(Weights.Weights[Weights.Bones[0] == 1 ? 0 : 1]) / static_cast<float>(FMeshWeights::Whole);
        FVector& Position = Sheet.Vertices[Corner].Position;
        const float Along = Position.X - Joint.X;
        const FVector Turned(Joint.X + Along * LMathLibrary::Cos(1.0f), Position.Y, Along * LMathLibrary::Sin(1.0f));
        Position = Position * (1.0f - Share) + Turned * Share;
    }
    CHECK(FClusterLevelTest::GetFarthest(Sheet, Full, Shown) < 6.0f);
}

TEST_CASE("No simpler copy of a flat floor has triangles so thin that a picture shows holes along them")
{
    // Flat, and turned so that no two rows round the same way
    static constexpr int32 Cells = 128;
    const FVector Along(0.8f, 0.6f, 0.0f);
    const FVector Beside(-0.6f, 0.8f, 0.0f);
    FMeshData Floor;
    for (int32 Place = 0; Place < (Cells + 1) * (Cells + 1); ++Place)
    {
        const int32 X = Place % (Cells + 1);
        const int32 Y = Place / (Cells + 1);
        FMeshVertex Vertex;
        Vertex.Position = Along * (static_cast<float>(X) * 50.0f + 13.0f) + Beside * (static_cast<float>(Y) * 50.0f);
        Vertex.Normal = FVector::Up();
        Vertex.TextureCoordinate = FVector2(static_cast<float>(X), static_cast<float>(Y)) / static_cast<float>(Cells);
        Floor.Vertices.Add(Vertex);
        if (X < Cells && Y < Cells)
        {
            const uint32 At = static_cast<uint32>(Place);
            const uint32 Next = At + static_cast<uint32>(Cells + 1);
            Floor.Indices.Append({At, Next, At + 1, Next + 1, At + 1, Next});
        }
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Floor.Indices.Num());
    Floor.Sections.Add(Section);
    Floor.Materials.Add(FMeshMaterial());
    LMeshesLibrary::Finish(Floor);
    LMeshClustersLibrary::Cut(Floor);
    int32 Thin = 0;
    for (int32 Corner = 0; Corner < Floor.Indices.Num(); Corner += 3)
    {
        const FVector& A = Floor.Vertices[static_cast<int32>(Floor.Indices[Corner])].Position;
        const FVector& B = Floor.Vertices[static_cast<int32>(Floor.Indices[Corner + 1])].Position;
        const FVector& C = Floor.Vertices[static_cast<int32>(Floor.Indices[Corner + 2])].Position;
        const float Longest = LMathLibrary::Max((B - A).LengthSquared(), LMathLibrary::Max((C - B).LengthSquared(), (A - C).LengthSquared()));
        Thin += FVector::CrossProduct(B - A, C - A).Length() < Longest * 0.002f ? 1 : 0;
    }
    CHECK(Thin == 0);
}

TEST_CASE("A surface that only light shows as rough keeps its detail longer than a smooth one")
{
    // The same flat floor twice; the corners of the rough one face a little other way each
    static constexpr int32 Cells = 64;
    float Errors[2] = {0.0f, 0.0f};
    for (int32 Rough = 0; Rough < 2; ++Rough)
    {
        FMeshData Floor;
        for (int32 Place = 0; Place < (Cells + 1) * (Cells + 1); ++Place)
        {
            const int32 X = Place % (Cells + 1);
            const int32 Y = Place / (Cells + 1);
            FMeshVertex Vertex;
            Vertex.Position = FVector(static_cast<float>(X), static_cast<float>(Y), 0.0f) * 10.0f;
            const FVector Tilt(LMathLibrary::Sin(static_cast<float>(Place) * 2.3f), LMathLibrary::Cos(static_cast<float>(Place) * 3.1f), 0.0f);
            Vertex.Normal = (FVector::Up() + Tilt * (0.3f * static_cast<float>(Rough))).GetSafeNormal();
            Floor.Vertices.Add(Vertex);
            if (X < Cells && Y < Cells)
            {
                const uint32 At = static_cast<uint32>(Place);
                const uint32 Next = At + static_cast<uint32>(Cells + 1);
                Floor.Indices.Append({At, Next, At + 1, Next + 1, At + 1, Next});
            }
        }
        FMeshSection Section;
        Section.IndexCount = static_cast<uint32>(Floor.Indices.Num());
        Floor.Sections.Add(Section);
        Floor.Materials.Add(FMeshMaterial());
        LMeshesLibrary::Finish(Floor);
        LMeshClustersLibrary::Cut(Floor);
        REQUIRE(!Floor.ClusterGroups.IsEmpty());

        // The groups that stray least are the last
        Errors[Rough] = Floor.ClusterGroups.Last().Error;
    }
    CHECK(Errors[0] < 0.1f);
    CHECK(Errors[1] > 2.0f);
}

TEST_CASE("A trimmed mesh shows what the whole one shows to every view that allows its error, in less memory")
{
    FMeshData Ring = FClusterLevelTest::MakeRing(192, 96, 2);
    Ring.GridOffset = FVector(3.0f, 4.0f, 5.0f);
    LMeshClustersLibrary::Cut(Ring);
    const FVector Grid = Ring.BoundsMin + Ring.GridOffset;
    const TArray<float> Errors = LMeshClustersLibrary::GetLevelErrors(Ring);
    REQUIRE(Errors.Num() > 4);
    CHECK(Errors[0] == 0.0f);
    FMeshData Last = Ring;
    for (int32 Level = 1; Level < Errors.Num(); ++Level)
    {
        CHECK(Errors[Level] >= Errors[Level - 1]);
        FMeshData Trimmed = Ring;
        LMeshClustersLibrary::Trim(Trimmed, Errors[Level]);
        CHECK(Trimmed.Vertices.Num() < Last.Vertices.Num());
        CHECK(Trimmed.Indices.Num() < Last.Indices.Num());
        CHECK((Trimmed.BoundsMin + Trimmed.GridOffset).Equals(Grid, 0.01f));

        // Its sections hold its finest clusters, which close the surface; physics and picking use those
        TArray<uint32> Finest;
        for (const FMeshSection& Section : Trimmed.Sections)
        {
            Finest.Append(&Trimmed.Indices[static_cast<int32>(Section.FirstIndex)], static_cast<int32>(Section.IndexCount));
        }
        CHECK(FClusterLevelTest::CountOpenEdges(Trimmed, Finest) == 0);
        CHECK(LMeshesLibrary::GetFullTriangles(Trimmed).Num() == Finest.Num() / 3);

        // Taking it from one that is trimmed already gives the same
        LMeshClustersLibrary::Trim(Last, Errors[Level]);
        CHECK(Last.Indices == Trimmed.Indices);
        CHECK(Last.Vertices.Num() == Trimmed.Vertices.Num());
        for (const FDetailView& View : FClusterLevelTest::MakeViews())
        {
            const TArray<uint32> Shown = FClusterLevelTest::GetShown(Trimmed, View);
            REQUIRE(FClusterLevelTest::CountOpenEdges(Trimmed, Shown) == 0);
            if (View.PerDistance == 0.0f && View.Base >= Errors[Level])
            {
                REQUIRE(Shown.Num() == FClusterLevelTest::GetShown(Ring, View).Num());
            }
        }
        Last = MoveTemp(Trimmed);
    }
}

TEST_CASE("The clusters a far view shows come first among those of their section")
{
    FMeshData Ring = FClusterLevelTest::MakeRing(192, 96, 3);
    LMeshClustersLibrary::Cut(Ring);
    for (int32 Index = 1; Index < Ring.ClusterGroups.Num(); ++Index)
    {
        // Groups that stray about as much are sorted by place, so one may stray up to twice as much as one before it
        const FMeshClusterGroup& Last = Ring.ClusterGroups[Index - 1];
        const FMeshClusterGroup& Group = Ring.ClusterGroups[Index];
        CHECK((Group.Section > Last.Section || Group.Error < Last.Error * 2.0f));
        CHECK((Group.Section > Last.Section || Group.FirstCluster == Last.FirstCluster + Last.ClusterCount));
    }
    for (int32 Index = 1; Index < Ring.Clusters.Num(); ++Index)
    {
        CHECK(Ring.Clusters[Index].Section >= Ring.Clusters[Index - 1].Section);
    }
}

TEST_CASE("A sphere made to hold another holds both")
{
    for (int32 Try = 0; Try < 200; ++Try)
    {
        const float Turn = static_cast<float>(Try);
        const FVector Center(3.0f, -2.0f, 1.0f);
        const float Radius = 1.0f + static_cast<float>(Try % 7);
        const FVector Other = Center + FVector(LMathLibrary::Cos(Turn), LMathLibrary::Sin(Turn), 0.5f) * static_cast<float>(Try % 5);
        const float OtherRadius = 1.0f + static_cast<float>(Try % 11);
        FVector Both = Center;
        float BothRadius = Radius;
        LMeshDetailLibrary::Enclose(Both, BothRadius, Other, OtherRadius);
        REQUIRE((Center - Both).Length() + Radius <= BothRadius * 1.0001f);
        REQUIRE((Other - Both).Length() + OtherRadius <= BothRadius * 1.0001f);
        REQUIRE(BothRadius <= LMathLibrary::Max(LMathLibrary::Max(Radius, OtherRadius), ((Other - Center).Length() + Radius + OtherRadius) * 0.5f) * 1.001f);
    }
}

TEST_CASE("A block of clusters is skipped only when none of them shows")
{
    FMeshData Ring = FClusterLevelTest::MakeRing(384, 192, 2);
    LMeshClustersLibrary::Cut(Ring);
    const TArray<FMeshClusterBlock> Blocks = LMeshDetailLibrary::GetClusterBlocks(Ring);

    // Every cluster is in one block, inside of its sphere
    int32 Next = 0;
    FVector Center = Blocks[0].DetailCenter;
    float Radius = Blocks[0].DetailRadius;
    for (const FMeshClusterBlock& Block : Blocks)
    {
        LMeshDetailLibrary::Enclose(Center, Radius, Block.DetailCenter, Block.DetailRadius);
        CHECK(Block.FirstCluster == Next);
        CHECK((Block.ClusterCount > 0 && Block.ClusterCount <= LMeshDetailLibrary::BlockSize));
        Next += Block.ClusterCount;
        for (int32 Index = Block.FirstCluster; Index < Next; ++Index)
        {
            const FMeshCluster& Cluster = Ring.Clusters[Index];
            CHECK(Cluster.Section == Block.Section);
            CHECK((Cluster.Center - Block.Center).Length() + Cluster.Radius <= Block.Radius * 1.0001f);
        }
    }
    CHECK(Next == Ring.Clusters.Num());

    // From close by to far away, what the test of blocks skips shows nothing, and it skips a good part. The errors
    // of the groups tell where the clusters that show end
    const TArray<float> LaterErrors = LMeshDetailLibrary::GetLaterErrors(Ring);
    int32 Tested = 0;
    int32 Skipped = 0;
    for (int32 Step = 0; Step < 40; ++Step)
    {
        const float Distance = 300.0f * LMathLibrary::Pow(1.2f, static_cast<float>(Step));
        const FVector Way(LMathLibrary::Cos(static_cast<float>(Step)), LMathLibrary::Sin(static_cast<float>(Step)), 0.3f);
        const FDetailView View = FDetailView::Perspective(Way * Distance, 0.0016f, 1.0f);
        for (const FMeshClusterBlock& Block : Blocks)
        {
            const bool bMayShow = LMeshDetailLibrary::MayShowBlock(Block, View);
            Tested += 1;
            Skipped += bMayShow ? 0 : 1;
            for (int32 Index = Block.FirstCluster; Index < Block.FirstCluster + Block.ClusterCount; ++Index)
            {
                const bool bShown = LMeshDetailLibrary::IsClusterShown(Ring, Index, View);
                CHECK((!bShown || bMayShow));
            }
        }
        for (int32 Index = 0; Index < Ring.ClusterGroups.Num(); ++Index)
        {
            const FMeshClusterGroup& Group = Ring.ClusterGroups[Index];
            if (LaterErrors[Index] <= View.GetAllowedError(Center, Radius))
            {
                CHECK(!LMeshDetailLibrary::IsClusterShown(Ring, Group.FirstCluster, View));
            }
        }
    }
    CHECK(Skipped > Tested / 3);
}
