#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/FMeshCornerLevel.h"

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

            // Straying far less than it may would keep triangles that nobody sees; the error is a bound, so it rarely gets close
            CHECK(Farthest > Error * 0.3f);
            Before = Shown.Num();
        }
    }
}

TEST_CASE("A mesh with bones keeps the corners that far views need first")
{
    FMeshData Ring = FClusterLevelTest::MakeRing(384, 192);
    Ring.Weights.SetNum(Ring.Vertices.Num());
    LMeshClustersLibrary::Cut(Ring);
    REQUIRE(Ring.Weights.Num() == Ring.Vertices.Num());
    const TArray<FMeshCornerLevel> Levels = LMeshDetailLibrary::GetCornerLevels(Ring);
    REQUIRE(Levels.Num() > 3);
    CHECK(Levels[0].Error == 0.0f);
    CHECK(Levels.Last().CornerCount < Ring.Vertices.Num() / 20);
    for (const FMeshCornerLevel& Level : Levels)
    {
        // What a view shows that allows the error of a level has only the corners of that level
        const TArray<uint32> Shown = FClusterLevelTest::GetShown(Ring, FDetailView::Orthographic(1.0f, Level.Error));
        uint32 Last = 0;
        for (const uint32 Corner : Shown)
        {
            Last = LMathLibrary::Max(Last, Corner);
        }
        CHECK(!Shown.IsEmpty());
        CHECK(static_cast<int32>(Last) < Level.CornerCount);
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

TEST_CASE("Loose leaves get fewer with distance and cover the same area")
{
    // Two thousand small leaves in a ball, each of two triangles
    FMeshData Crown;
    for (int32 Index = 0; Index < 2000; ++Index)
    {
        const float Turn = static_cast<float>(Index) * 2.4f;
        const float Height = 1.0f - (static_cast<float>(Index) + 0.5f) / 1000.0f;
        const float Flat = LMathLibrary::Sqrt(1.0f - Height * Height);
        const FVector Out(LMathLibrary::Cos(Turn) * Flat, LMathLibrary::Sin(Turn) * Flat, Height);
        const FVector Side = FVector(-LMathLibrary::Sin(Turn), LMathLibrary::Cos(Turn), 0.0f) * 3.0f;
        const FVector Along = FVector::CrossProduct(Out, Side).GetSafeNormal() * 10.0f;
        const uint32 First = static_cast<uint32>(Crown.Vertices.Num());
        for (const FVector& Corner : {Side * -1.0f, Along * -1.0f, Side, Along})
        {
            FMeshVertex Vertex;
            Vertex.Position = Out * 300.0f + Corner;
            Vertex.Normal = Out;
            Crown.Vertices.Add(Vertex);
        }
        Crown.Indices.Append({First, First + 1, First + 2, First, First + 2, First + 3});
    }
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Crown.Indices.Num());
    Crown.Sections.Add(Section);
    Crown.Materials.Add(FMeshMaterial());
    LMeshesLibrary::Finish(Crown);
    const FVector Low = Crown.BoundsMin;
    const FVector High = Crown.BoundsMax;
    LMeshClustersLibrary::Cut(Crown);

    const auto GetArea = [&Crown](TArrayView<const uint32> Corners)
    {
        float Area = 0.0f;
        for (int32 Corner = 0; Corner < Corners.Num(); Corner += 3)
        {
            const FVector A = Crown.Vertices[static_cast<int32>(Corners[Corner])].Position;
            const FVector B = Crown.Vertices[static_cast<int32>(Corners[Corner + 1])].Position;
            const FVector C = Crown.Vertices[static_cast<int32>(Corners[Corner + 2])].Position;
            Area += 0.5f * FVector::CrossProduct(B - A, C - A).Length();
        }
        return Area;
    };
    const TArray<uint32> Near =
        FClusterLevelTest::GetShown(Crown, FDetailView::Perspective(FVector(400.0f, 0.0f, 0.0f), 0.001f, 1.0f));
    const TArray<uint32> Far =
        FClusterLevelTest::GetShown(Crown, FDetailView::Perspective(FVector(20000.0f, 0.0f, 0.0f), 0.001f, 1.0f));
    CHECK(Near.Num() == 2000 * 6);
    CHECK(Far.Num() * 8 < Near.Num());
    CHECK(GetArea(Far) == doctest::Approx(GetArea(Near)).epsilon(0.1));

    // Grown leaves stay in the box of the mesh
    bool bInside = true;
    for (const FMeshVertex& Vertex : Crown.Vertices)
    {
        bInside = bInside && FVector::Min(Vertex.Position, Low) == Low && FVector::Max(Vertex.Position, High) == High;
    }
    CHECK(bInside);
}
