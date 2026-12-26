#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"

#include "Assets/Meshes/Libraries/LClusterLevelsLibrary.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Core/Misc/Libraries/LHashLibrary.h"

#include <meshoptimizer.h>

/** The most triangles and corners that meshoptimizer puts in one cluster */
static constexpr int32 MostSmallTriangles = 512;
static constexpr int32 MostSmallCorners = 256;

/** How much clusters that face one way count over full ones, from 0 to 1 */
static constexpr float ConeWeight = 0.25f;

FMeshClusterSet LMeshClustersLibrary::Split(const FMeshData& Data, int32 MaxTriangles)
{
    // One section at a time, so a cluster has one material and one part
    FMeshClusterSet Set;
    const int32 Most = LMathLibrary::Clamp(MaxTriangles, 1, MostSmallTriangles);
    for (int32 Index = 0; Index < Data.Sections.Num(); ++Index)
    {
        const FMeshSection& Section = Data.Sections[Index];
        const TArray<int32> Triangles = GetTriangles(Data, Section);
        if (Triangles.IsEmpty())
        {
            continue;
        }
        const int32 First = Set.Clusters.Num();
        SplitSmall(Set, Data, Triangles, Most);
        for (int32 Cluster = First; Cluster < Set.Clusters.Num(); ++Cluster)
        {
            Set.Clusters[Cluster].Section = Index;
            Measure(Set.Clusters[Cluster], Set, Data);
        }
    }
    return Set;
}

void LMeshClustersLibrary::Cut(FMeshData& Data, MJobSystem* Jobs, bool bKeepBorder)
{
    FMeshClusterSet Set = Split(Data);
    Data.Clusters.Clear();
    Data.ClusterGroups.Clear();
    if (Set.Clusters.IsEmpty())
    {
        return;
    }
    MarkClosed(Data);
    TArray<FMeshClusterGroup> Groups;
    LClusterLevelsLibrary::Add(Data, Set, Groups, Jobs, bKeepBorder);
    PutInOrder(Data, Set, Groups);
    PutCornersInOrder(Data);

    // The tree of boxes names triangles by number, so it is made again
    LMeshesLibrary::Finish(Data);
}

uint64 LMeshClustersLibrary::GetOrderKey(const FMeshClusterGroup& Group, const FVector& Min, const FVector& Max)
{
    // One step for each doubling of the error, then the place
    const float Doublings = Group.Error > 0.0f ? LMathLibrary::Floor(LMathLibrary::Log2(Group.Error)) : -MostDoublings;
    const uint64 Key = static_cast<uint64>(MostDoublings - LMathLibrary::Clamp(Doublings, -MostDoublings, MostDoublings));
    return Key << (3 * PlaceBits) | GetPlaceKey(Group.Center, Min, Max);
}

uint64 LMeshClustersLibrary::GetPlaceKey(const FVector& Point, const FVector& Min, const FVector& Max)
{
    uint64 Key = 0;
    const FVector Size = Max - Min;
    const float Longest = LMathLibrary::Max(LMathLibrary::Max(Size.X, LMathLibrary::Max(Size.Y, Size.Z)), 1.0e-6f);
    const FVector Place = (Point - Min) / Longest;
    const float Steps = static_cast<float>((1 << PlaceBits) - 1);
    for (int32 Bit = PlaceBits - 1; Bit >= 0; --Bit)
    {
        for (const float Along : {Place.X, Place.Y, Place.Z})
        {
            Key = (Key << 1) | ((static_cast<uint64>(LMathLibrary::Clamp(Along, 0.0f, 1.0f) * Steps) >> Bit) & 1);
        }
    }
    return Key;
}

void LMeshClustersLibrary::PutInOrder(FMeshData& Data, const FMeshClusterSet& Set, TArrayView<const FMeshClusterGroup> Groups)
{
    // The groups that stray most come first, so the clusters that a far view needs are the first ones of a section
    TArray<int32> GroupOrder;
    TArray<uint64> Keys;
    FVector Min = Groups.IsEmpty() ? FVector() : Groups[0].Center;
    FVector Max = Min;
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        GroupOrder.Add(Index);
        Min = FVector::Min(Min, Groups[Index].Center);
        Max = FVector::Max(Max, Groups[Index].Center);
    }
    for (const FMeshClusterGroup& Group : Groups)
    {
        Keys.Add(GetOrderKey(Group, Min, Max));
    }
    GroupOrder.StableSort([&Groups](int32 A, int32 B)
    {
        return Groups[A].Section != Groups[B].Section ? Groups[A].Section < Groups[B].Section
                                                      : Groups[A].Error > Groups[B].Error;
    });

    // After the first block, neighbors among those that stray about as much lie side by side, so that whole blocks
    // are out of sight
    TArray<int32> Counts;
    TArray<int32> Before;
    Counts.SetNum(Groups.Num());
    Before.SetNum(Data.Sections.Num());
    for (const FMeshCluster& Cluster : Set.Clusters)
    {
        ++(Cluster.Parent == -1 ? Before[Cluster.Section] : Counts[Cluster.Parent]);
    }
    for (int32 Rank = 0; Rank < GroupOrder.Num(); ++Rank)
    {
        const int32 Index = GroupOrder[Rank];
        Keys[Index] = Before[Groups[Index].Section] < LMeshDetailLibrary::BlockSize ? static_cast<uint64>(Rank) : Keys[Index];
        Before[Groups[Index].Section] += Counts[Index];
    }
    GroupOrder.StableSort([&Groups, &Keys](int32 A, int32 B)
    {
        return Groups[A].Section != Groups[B].Section ? Groups[A].Section < Groups[B].Section : Keys[A] < Keys[B];
    });
    TArray<int32> Ranks;
    Ranks.SetNum(Groups.Num());
    for (int32 Rank = 0; Rank < GroupOrder.Num(); ++Rank)
    {
        Ranks[GroupOrder[Rank]] = Rank;
        Data.ClusterGroups.Add(Groups[GroupOrder[Rank]]);
    }

    // Those that nothing simpler replaces come before all others
    const auto GetRank = [&Set, &Ranks](int32 Cluster)
    {
        const int32 Parent = Set.Clusters[Cluster].Parent;
        return Parent == -1 ? -1 : Ranks[Parent];
    };
    TArray<int32> Order;
    for (int32 Index = 0; Index < Set.Clusters.Num(); ++Index)
    {
        Order.Add(Index);
    }
    Order.StableSort([&Set, &GetRank](int32 A, int32 B)
    {
        const int32 SectionA = Set.Clusters[A].Section;
        const int32 SectionB = Set.Clusters[B].Section;
        return SectionA != SectionB ? SectionA < SectionB : GetRank(A) < GetRank(B);
    });

    // First the full triangles of each section in a row, as it is drawn whole too, then the simpler ones
    TArray<uint32> Indices;
    TArray<int32> Firsts;
    Firsts.SetNum(Set.Clusters.Num());
    const auto AddTriangles = [&Data, &Set, &Indices, &Firsts](int32 Index)
    {
        const FMeshCluster& Cluster = Set.Clusters[Index];
        Firsts[Index] = Indices.Num() / 3;
        for (int32 Place = 0; Place < Cluster.TriangleCount; ++Place)
        {
            const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Place];
            Indices.Append({GetCorner(Data, Triangle, 0), GetCorner(Data, Triangle, 1), GetCorner(Data, Triangle, 2)});
        }
    };
    for (FMeshSection& Section : Data.Sections)
    {
        Section.FirstIndex = 0;
        Section.IndexCount = 0;
    }
    for (const int32 Index : Order)
    {
        const FMeshCluster& Cluster = Set.Clusters[Index];
        if (Cluster.Group == -1)
        {
            FMeshSection& Section = Data.Sections[Cluster.Section];
            Section.FirstIndex = Section.IndexCount == 0 ? static_cast<uint32>(Indices.Num()) : Section.FirstIndex;
            Section.IndexCount += static_cast<uint32>(Cluster.TriangleCount * 3);
            AddTriangles(Index);
        }
    }
    for (const int32 Index : Order)
    {
        if (Set.Clusters[Index].Group != -1)
        {
            AddTriangles(Index);
        }
    }
    for (const int32 Index : Order)
    {
        FMeshCluster Cluster = Set.Clusters[Index];
        Cluster.FirstTriangle = Firsts[Index];
        Cluster.Group = Cluster.Group == -1 ? -1 : Ranks[Cluster.Group];
        Cluster.Parent = Cluster.Parent == -1 ? -1 : Ranks[Cluster.Parent];
        if (Cluster.Parent != -1)
        {
            FMeshClusterGroup& Group = Data.ClusterGroups[Cluster.Parent];
            Group.FirstCluster = Group.ClusterCount == 0 ? Data.Clusters.Num() : Group.FirstCluster;
            ++Group.ClusterCount;
        }
        Data.Clusters.Add(Cluster);
    }
    Data.Indices = MoveTemp(Indices);
}

void LMeshClustersLibrary::PutCornersInOrder(FMeshData& Data)
{
    if (Data.Weights.IsEmpty())
    {
        return;
    }
    const TArray<float> Errors = LMeshDetailLibrary::GetCornerErrors(Data);
    TArray<int32> Order;
    Order.Reserve(Errors.Num());
    for (int32 Corner = 0; Corner < Errors.Num(); ++Corner)
    {
        Order.Add(Corner);
    }
    Order.StableSort([&Errors](int32 A, int32 B) { return Errors[A] > Errors[B]; });
    const auto Sort = [&Order](auto& Values)
    {
        if (Values.Num() == Order.Num())
        {
            const auto Before = MoveTemp(Values);
            Values.Clear();
            Values.Reserve(Order.Num());
            for (const int32 Corner : Order)
            {
                Values.Add(Before[Corner]);
            }
        }
    };
    Sort(Data.Vertices);
    Sort(Data.Tangents);
    Sort(Data.Weights);
    TArray<uint32> Places;
    Places.SetNum(Order.Num());
    for (int32 Place = 0; Place < Order.Num(); ++Place)
    {
        Places[Order[Place]] = static_cast<uint32>(Place);
    }
    for (uint32& Index : Data.Indices)
    {
        Index = Places[static_cast<int32>(Index)];
    }
}

TArray<float> LMeshClustersLibrary::GetLevelErrors(const FMeshData& Data)
{
    TArray<float> Errors;
    Errors.Add(0.0f);
    for (const FMeshCluster& Cluster : Data.Clusters)
    {
        if (Cluster.Group == -1)
        {
            continue;
        }
        while (Errors.Num() <= Cluster.Level)
        {
            Errors.Add(0.0f);
        }
        Errors[Cluster.Level] = LMathLibrary::Max(Errors[Cluster.Level], Data.ClusterGroups[Cluster.Group].Error);
    }
    for (int32 Level = 1; Level < Errors.Num(); ++Level)
    {
        Errors[Level] = LMathLibrary::Max(Errors[Level], Errors[Level - 1]);
    }
    return Errors;
}

void LMeshClustersLibrary::Trim(FMeshData& Data, float Error)
{
    // A copy never strays less than what it was made from, so what goes away is always the finest
    TArray<int32> Groups;
    TArray<FMeshClusterGroup> KeptGroups;
    for (const FMeshClusterGroup& Group : Data.ClusterGroups)
    {
        Groups.Add(Group.Error > Error ? KeptGroups.Num() : -1);
        if (Group.Error > Error)
        {
            KeptGroups.Add(Group);
            KeptGroups.Last().ClusterCount = 0;
        }
    }
    if (KeptGroups.Num() == Data.ClusterGroups.Num())
    {
        return;
    }
    TArray<FMeshCluster> Kept;
    for (const FMeshCluster& Cluster : Data.Clusters)
    {
        if (Cluster.Parent != -1 && Groups[Cluster.Parent] == -1)
        {
            continue;
        }
        FMeshCluster Moved = Cluster;
        Moved.Group = Cluster.Group == -1 ? -1 : Groups[Cluster.Group];
        Moved.Parent = Cluster.Parent == -1 ? -1 : Groups[Cluster.Parent];
        if (Moved.Parent != -1)
        {
            FMeshClusterGroup& Group = KeptGroups[Moved.Parent];
            Group.FirstCluster = Group.ClusterCount == 0 ? Kept.Num() : Group.FirstCluster;
            ++Group.ClusterCount;
        }
        Kept.Add(Moved);
    }

    // The finest clusters that are left fill each section, and the simpler ones follow
    const TArray<uint32> Indices = MoveTemp(Data.Indices);
    Data.Indices.Clear();
    for (FMeshSection& Section : Data.Sections)
    {
        Section.FirstIndex = 0;
        Section.IndexCount = 0;
    }
    for (const bool bFinest : {true, false})
    {
        for (FMeshCluster& Cluster : Kept)
        {
            if ((Cluster.Group == -1) != bFinest)
            {
                continue;
            }
            if (bFinest)
            {
                FMeshSection& Section = Data.Sections[Cluster.Section];
                Section.FirstIndex =
                    Section.IndexCount == 0 ? static_cast<uint32>(Data.Indices.Num()) : Section.FirstIndex;
                Section.IndexCount += static_cast<uint32>(Cluster.TriangleCount * 3);
            }
            const int32 First = Cluster.FirstTriangle * 3;
            Cluster.FirstTriangle = Data.Indices.Num() / 3;
            Data.Indices.Append(Indices.GetData() + First, Cluster.TriangleCount * 3);
        }
    }
    Data.Clusters = MoveTemp(Kept);
    Data.ClusterGroups = MoveTemp(KeptGroups);
    DropUnusedCorners(Data);
    PutCornersInOrder(Data);

    // The grid of a material stays where it was
    const FVector Grid = Data.BoundsMin + Data.GridOffset;
    LMeshesLibrary::Finish(Data);
    Data.GridOffset = Grid - Data.BoundsMin;
}

void LMeshClustersLibrary::DropUnusedCorners(FMeshData& Data)
{
    static constexpr uint32 Unused = 0xFFFFFFFFu;
    const bool bTangents = Data.Tangents.Num() == Data.Vertices.Num();
    TArray<uint32> Places;
    Places.SetNum(Data.Vertices.Num(), Unused);
    const bool bWeights = Data.Weights.Num() == Data.Vertices.Num();
    TArray<FMeshVertex> Vertices;
    TArray<FMeshTangent> Tangents;
    TArray<FMeshWeights> Weights;
    for (uint32& Index : Data.Indices)
    {
        const int32 Corner = static_cast<int32>(Index);
        if (Places[Corner] == Unused)
        {
            Places[Corner] = static_cast<uint32>(Vertices.Num());
            Vertices.Add(Data.Vertices[Corner]);
            if (bTangents)
            {
                Tangents.Add(Data.Tangents[Corner]);
            }
            if (bWeights)
            {
                Weights.Add(Data.Weights[Corner]);
            }
        }
        Index = Places[Corner];
    }
    Data.Vertices = MoveTemp(Vertices);
    Data.Tangents = MoveTemp(Tangents);
    Data.Weights = MoveTemp(Weights);
}

FMeshClusterSet LMeshClustersLibrary::SplitPieces(const FMeshData& Data, int32 MaxTriangles)
{
    FMeshClusterSet Set;
    TArray<int32> Triangles = LMeshesLibrary::GetFullTriangles(Data);
    if (Triangles.IsEmpty() || MaxTriangles < 1)
    {
        return Set;
    }
    Set.Triangles.Reserve(Triangles.Num());
    SplitLarge(Set, Data, MoveTemp(Triangles), MaxTriangles);
    for (FMeshCluster& Piece : Set.Clusters)
    {
        Measure(Piece, Set, Data);
    }
    return Set;
}

TArray<int32> LMeshClustersLibrary::GetTriangles(const FMeshData& Data, const FMeshSection& Section)
{
    // A corner out of range leaves its triangle out
    TArray<int32> Triangles;
    const int32 Last =
        LMathLibrary::Min(static_cast<int32>((Section.FirstIndex + Section.IndexCount) / 3), Data.Indices.Num() / 3);
    for (int32 Triangle = static_cast<int32>(Section.FirstIndex / 3); Triangle < Last; ++Triangle)
    {
        const uint32 Highest = LMathLibrary::Max(GetCorner(Data, Triangle, 0),
            LMathLibrary::Max(GetCorner(Data, Triangle, 1), GetCorner(Data, Triangle, 2)));
        if (Highest < static_cast<uint32>(Data.Vertices.Num()))
        {
            Triangles.Add(Triangle);
        }
    }
    return Triangles;
}

void LMeshClustersLibrary::SplitSmall(
    FMeshClusterSet& Set, const FMeshData& Data, TArrayView<const int32> Triangles, int32 MaxTriangles)
{
    // The clusters come back by corner, so each triangle is found again among those that start at the same one
    TArray<uint32> Indices;
    Indices.Reserve(Triangles.Num() * 3);
    TArray<int32> Heads;
    Heads.SetNum(Data.Vertices.Num(), -1);
    TArray<int32> Nexts;
    Nexts.SetNum(Triangles.Num(), -1);
    for (int32 Index = Triangles.Num() - 1; Index >= 0; --Index)
    {
        int32& Head = Heads[static_cast<int32>(GetCorner(Data, Triangles[Index], 0))];
        Nexts[Index] = Head;
        Head = Index;
    }
    for (const int32 Triangle : Triangles)
    {
        Indices.Append({GetCorner(Data, Triangle, 0), GetCorner(Data, Triangle, 1), GetCorner(Data, Triangle, 2)});
    }
    const auto Take = [&Heads, &Nexts, &Indices](const uint32* Corners)
    {
        int32* Link = &Heads[static_cast<int32>(Corners[0])];
        while (Indices[*Link * 3 + 1] != Corners[1] || Indices[*Link * 3 + 2] != Corners[2])
        {
            Link = &Nexts[*Link];
        }
        const int32 Found = *Link;
        *Link = Nexts[Found];
        return Found;
    };
    TArray<int32> Counts;
    const TArray<uint32> Ordered = Order(Data.Vertices, Indices, MaxTriangles, Counts);
    int32 Corner = 0;
    for (const int32 Count : Counts)
    {
        FMeshCluster Cluster;
        Cluster.FirstTriangle = Set.Triangles.Num();
        Cluster.TriangleCount = Count;
        for (int32 Index = 0; Index < Count; ++Index, Corner += 3)
        {
            Set.Triangles.Add(Triangles[Take(&Ordered[Corner])]);
        }
        Set.Clusters.Add(Cluster);
    }
}

TArray<uint32> LMeshClustersLibrary::Order(TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Indices,
    int32 MaxTriangles, TArray<int32>& OutCounts)
{
    const size_t IndexCount = static_cast<size_t>(Indices.Num());
    const size_t Most = static_cast<size_t>(MaxTriangles);
    TArray<meshopt_Meshlet> Pieces;
    Pieces.SetNum(static_cast<int32>(meshopt_buildMeshletsBound(IndexCount, MostSmallCorners, Most)));
    TArray<uint32> Corners;
    Corners.SetNum(Indices.Num());
    TArray<uint8> Locals;
    Locals.SetNum(Indices.Num());
    const size_t Count = meshopt_buildMeshlets(Pieces.GetData(), Corners.GetData(), Locals.GetData(), Indices.GetData(),
        IndexCount, &Vertices[0].Position.X, static_cast<size_t>(Vertices.Num()), sizeof(FMeshVertex),
        MostSmallCorners, Most, ConeWeight);
    TArray<uint32> Ordered;
    Ordered.Reserve(Indices.Num());
    for (int32 Index = 0; Index < static_cast<int32>(Count); ++Index)
    {
        const meshopt_Meshlet& Piece = Pieces[Index];
        OutCounts.Add(static_cast<int32>(Piece.triangle_count));
        for (uint32 Local = 0; Local < Piece.triangle_count * 3; ++Local)
        {
            const uint8 Place = Locals[static_cast<int32>(Piece.triangle_offset + Local)];
            Ordered.Add(Corners[static_cast<int32>(Piece.vertex_offset + Place)]);
        }
    }
    return Ordered;
}

void LMeshClustersLibrary::SplitLarge(FMeshClusterSet& Set, const FMeshData& Data, TArray<int32> Triangles, int32 MaxTriangles)
{
    if (Triangles.Num() <= MaxTriangles)
    {
        FMeshCluster Cluster;
        Cluster.FirstTriangle = Set.Triangles.Num();
        Cluster.TriangleCount = Triangles.Num();
        Set.Triangles.Append(Triangles);
        Set.Clusters.Add(Cluster);
        return;
    }

    // Halved along the longest side of the box around the triangles' middles
    FVector Min = GetMiddle(Data, Triangles[0]);
    FVector Max = Min;
    for (const int32 Triangle : Triangles)
    {
        const FVector Middle = GetMiddle(Data, Triangle);
        Min = FVector::Min(Min, Middle);
        Max = FVector::Max(Max, Middle);
    }
    const FVector Size = Max - Min;
    const int32 Axis = Size.X >= Size.Y && Size.X >= Size.Z ? 0 : (Size.Y >= Size.Z ? 1 : 2);
    Triangles.StableSort([&Data, Axis](int32 A, int32 B)
    {
        return GetMiddle(Data, A)[Axis] < GetMiddle(Data, B)[Axis];
    });
    const int32 Half = Triangles.Num() / 2;
    TArray<int32> High;
    High.Append(Triangles.GetData() + Half, Triangles.Num() - Half);
    Triangles.SetNum(Half);
    SplitLarge(Set, Data, MoveTemp(Triangles), MaxTriangles);
    SplitLarge(Set, Data, MoveTemp(High), MaxTriangles);
}

void LMeshClustersLibrary::Measure(FMeshCluster& Cluster, const FMeshClusterSet& Set, const FMeshData& Data)
{
    static constexpr int32 FloatsPerCorner = 8;
    TArray<float> Values;
    Values.Reserve(Cluster.TriangleCount * 3 * FloatsPerCorner);
    TArray<FVector> Facings;
    Facings.Reserve(Cluster.TriangleCount);
    FVector Sum;
    for (int32 Index = 0; Index < Cluster.TriangleCount; ++Index)
    {
        const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Index];
        FVector Places[3];
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const FMeshVertex& Vertex = Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, Corner))];
            const FVector& Position = Vertex.Position;
            Places[Corner] = Position;
            const bool bFirst = Index == 0 && Corner == 0;
            Cluster.BoundsMin = bFirst ? Position : FVector::Min(Cluster.BoundsMin, Position);
            Cluster.BoundsMax = bFirst ? Position : FVector::Max(Cluster.BoundsMax, Position);
            Values.Append({Position.X, Position.Y, Position.Z, Vertex.Normal.X, Vertex.Normal.Y, Vertex.Normal.Z,
                Vertex.TextureCoordinate.X, Vertex.TextureCoordinate.Y});
        }

        // Seen from its front, a triangle turns so that its cross product points away
        const FVector Facing =
            FVector::CrossProduct(Places[2] - Places[0], Places[1] - Places[0]).GetSafeNormal(0.0f);
        if (!Facing.IsNearlyZero())
        {
            Facings.Add(Facing);
            Sum += Facing;
        }
    }
    Cluster.Center = (Cluster.BoundsMin + Cluster.BoundsMax) * 0.5f;
    Cluster.Radius = 0.0f;
    for (int32 Corner = 0; Corner < Values.Num(); Corner += FloatsPerCorner)
    {
        const FVector Position(Values[Corner], Values[Corner + 1], Values[Corner + 2]);
        Cluster.Radius = LMathLibrary::Max(Cluster.Radius, (Position - Cluster.Center).Length());
    }
    Cluster.Key = LHashLibrary::Floats(static_cast<uint64>(Cluster.TriangleCount), Values);

    // The cutoff is the sine of the widest angle to the axis, or 1 when a triangle turns past its side
    Cluster.ConeAxis = Sum.GetSafeNormal(0.0f);
    Cluster.ConeCutoff = 1.0f;
    float Least = Cluster.ConeAxis.IsNearlyZero() ? 0.0f : 1.0f;
    for (const FVector& Facing : Facings)
    {
        Least = LMathLibrary::Min(Least, FVector::DotProduct(Facing, Cluster.ConeAxis));
    }
    if (Least > 0.0f && !Facings.IsEmpty())
    {
        Cluster.ConeCutoff = LMathLibrary::Sqrt(LMathLibrary::Max(1.0f - Least * Least, 0.0f));
    }
}

TArray<int32> LMeshClustersLibrary::Update(FMeshClusterSet& Set, const FMeshData& Data, const FVector& Min, const FVector& Max)
{
    TArray<int32> Changed;
    for (const int32 Index : FindInBox(Set, Min, Max))
    {
        FMeshCluster& Cluster = Set.Clusters[Index];
        const uint64 Before = Cluster.Key;
        Measure(Cluster, Set, Data);
        if (Cluster.Key != Before)
        {
            Changed.Add(Index);
        }
    }
    return Changed;
}

TArray<int32> LMeshClustersLibrary::FindInBox(const FMeshClusterSet& Set, const FVector& Min, const FVector& Max)
{
    TArray<int32> Found;
    for (int32 Index = 0; Index < Set.Clusters.Num(); ++Index)
    {
        const FMeshCluster& Cluster = Set.Clusters[Index];
        if (Cluster.BoundsMin.X <= Max.X && Cluster.BoundsMax.X >= Min.X && Cluster.BoundsMin.Y <= Max.Y
            && Cluster.BoundsMax.Y >= Min.Y && Cluster.BoundsMin.Z <= Max.Z && Cluster.BoundsMax.Z >= Min.Z)
        {
            Found.Add(Index);
        }
    }
    return Found;
}

bool LMeshClustersLibrary::FacesAway(const FMeshCluster& Cluster, const FVector& Eye)
{
    if (Cluster.ConeCutoff >= 1.0f)
    {
        return false;
    }
    const FVector Toward = Cluster.Center - Eye;
    return FVector::DotProduct(Toward, Cluster.ConeAxis) >= Cluster.ConeCutoff * Toward.Length() + Cluster.Radius;
}

FMeshData LMeshClustersLibrary::MakeMesh(const FMeshData& Data, const FMeshClusterSet& Set, int32 Index)
{
    FMeshData Mesh;
    if (!Set.Clusters.IsValidIndex(Index))
    {
        return Mesh;
    }
    const FMeshCluster& Cluster = Set.Clusters[Index];
    const TArray<int32> Materials = GetMaterials(Data);
    TArray<int32> Triangles;
    Triangles.Append(Set.Triangles.GetData() + Cluster.FirstTriangle, Cluster.TriangleCount);
    Triangles.StableSort([&Materials](int32 A, int32 B)
    {
        return Materials[A] < Materials[B];
    });

    // Only the corners it uses, each once, and one section for each material
    TMap<uint32, uint32> Places;
    const bool bTangents = Data.Tangents.Num() == Data.Vertices.Num();
    for (const int32 Triangle : Triangles)
    {
        if (Mesh.Sections.IsEmpty() || Mesh.Sections.Last().Material != Materials[Triangle])
        {
            FMeshSection Section;
            Section.FirstIndex = static_cast<uint32>(Mesh.Indices.Num());
            Section.Material = Materials[Triangle];
            Mesh.Sections.Add(Section);
        }
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            const uint32 From = GetCorner(Data, Triangle, Corner);
            const uint32* const Known = Places.Find(From);
            uint32 Place = Known != nullptr ? *Known : 0;
            if (Known == nullptr)
            {
                Place = static_cast<uint32>(Mesh.Vertices.Num());
                Places.Add(From, Place);
                Mesh.Vertices.Add(Data.Vertices[static_cast<int32>(From)]);
                if (bTangents)
                {
                    Mesh.Tangents.Add(Data.Tangents[static_cast<int32>(From)]);
                }
            }
            Mesh.Indices.Add(Place);
        }
        Mesh.Sections.Last().IndexCount += 3;
    }
    Mesh.Materials = Data.Materials;
    Mesh.Images = Data.Images;
    LMeshesLibrary::Finish(Mesh);
    Mesh.GridOffset = Data.BoundsMin + Data.GridOffset - Mesh.BoundsMin;
    return Mesh;
}

void LMeshClustersLibrary::MarkClosed(FMeshData& Data)
{
    const TArray<uint32> Places = GetPlaces(Data);
    TArray<uint8> Done;
    Done.SetNum(Data.Sections.Num(), 0);
    for (int32 First = 0; First < Data.Sections.Num(); ++First)
    {
        if (Done[First] != 0)
        {
            continue;
        }

        // Light passes through a material with holes, so what it closes is open
        TArray<int32> Group;
        bool bWhole = true;
        for (int32 Index = First; Index < Data.Sections.Num(); ++Index)
        {
            const FMeshSection& Section = Data.Sections[Index];
            if (Section.Part == Data.Sections[First].Part)
            {
                Group.Add(Index);
                Done[Index] = 1;
                bWhole = bWhole
                    && !(Data.Materials.IsValidIndex(Section.Material)
                        && Data.Materials[Section.Material].AlphaCutoff > 0.0f);
            }
        }
        const bool bClosed = bWhole && IsClosed(Data, Group, Places);
        for (const int32 Index : Group)
        {
            Data.Sections[Index].bClosed = bClosed;
        }
    }
}

bool LMeshClustersLibrary::IsClosed(const FMeshData& Data, TArrayView<const int32> Sections, TArrayView<const uint32> Places)
{
    // Each edge must have one triangle on each side, which run along it in opposite directions
    TMap<uint64, int32> Edges;
    TArray<int32> Shells;
    for (int32 Place = 0; Place < Places.Num(); ++Place)
    {
        Shells.Add(Place);
    }
    const auto FindShell = [&Shells](int32 Place)
    {
        while (Shells[Place] != Place)
        {
            Shells[Place] = Shells[Shells[Place]];
            Place = Shells[Place];
        }
        return Place;
    };
    TArray<int32> Triangles;
    for (const int32 Index : Sections)
    {
        for (const int32 Triangle : GetTriangles(Data, Data.Sections[Index]))
        {
            int32 Corners[3];
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                Corners[Corner] = static_cast<int32>(Places[static_cast<int32>(GetCorner(Data, Triangle, Corner))]);
            }
            if (Corners[0] == Corners[1] || Corners[1] == Corners[2] || Corners[2] == Corners[0])
            {
                // A triangle without size closes nothing and opens nothing
                continue;
            }
            Triangles.Add(Triangle);
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                const int32 From = Corners[Corner];
                const int32 To = Corners[(Corner + 1) % 3];
                const uint64 Key = (static_cast<uint64>(From) << 32) | static_cast<uint64>(To);
                if (Edges.Contains(Key))
                {
                    return false;
                }
                Edges.Add(Key, Triangle);
                Shells[FindShell(From)] = FindShell(To);
            }
        }
    }
    for (const auto& [Key, Triangle] : Edges)
    {
        if (!Edges.Contains((Key << 32) | (Key >> 32)))
        {
            return false;
        }
    }

    // A shell turned inside out shows its backs to the light, so each must hold more than nothing
    TMap<int32, double> Volumes;
    for (const int32 Triangle : Triangles)
    {
        const FVector& A = Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, 0))].Position;
        const FVector& B = Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, 1))].Position;
        const FVector& C = Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, 2))].Position;
        const FVector Middle = A - (Data.BoundsMin + Data.BoundsMax) * 0.5f;
        Volumes.FindOrAdd(FindShell(static_cast<int32>(Places[static_cast<int32>(GetCorner(Data, Triangle, 0))]))) +=
            static_cast<double>(FVector::DotProduct(Middle, FVector::CrossProduct(C - A, B - A)));
    }
    for (const auto& [Shell, Volume] : Volumes)
    {
        if (Volume <= 0.0)
        {
            return false;
        }
    }
    return !Triangles.IsEmpty();
}

TArray<uint32> LMeshClustersLibrary::GetPlaces(const FMeshData& Data)
{
    // Sorted by place, and by number where the place is the same, so the first corner of each place leads
    TArray<uint32> Order;
    Order.Reserve(Data.Vertices.Num());
    for (int32 Index = 0; Index < Data.Vertices.Num(); ++Index)
    {
        Order.Add(static_cast<uint32>(Index));
    }
    Order.Sort([&Data](uint32 Left, uint32 Right)
    {
        const FVector& A = Data.Vertices[static_cast<int32>(Left)].Position;
        const FVector& B = Data.Vertices[static_cast<int32>(Right)].Position;
        return A.X != B.X ? A.X < B.X : (A.Y != B.Y ? A.Y < B.Y : (A.Z != B.Z ? A.Z < B.Z : Left < Right));
    });
    TArray<uint32> Places;
    Places.SetNum(Order.Num());
    uint32 First = 0;
    for (int32 Index = 0; Index < Order.Num(); ++Index)
    {
        const FVector& Place = Data.Vertices[static_cast<int32>(Order[Index])].Position;
        First = Index > 0 && Place == Data.Vertices[static_cast<int32>(First)].Position ? First : Order[Index];
        Places[static_cast<int32>(Order[Index])] = First;
    }
    return Places;
}

FVector LMeshClustersLibrary::GetMiddle(const FMeshData& Data, int32 Triangle)
{
    return Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, 0))].Position
        + Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, 1))].Position
        + Data.Vertices[static_cast<int32>(GetCorner(Data, Triangle, 2))].Position;
}

uint32 LMeshClustersLibrary::GetCorner(const FMeshData& Data, int32 Triangle, int32 Corner)
{
    return Data.Indices[Triangle * 3 + Corner];
}

TArray<int32> LMeshClustersLibrary::GetMaterials(const FMeshData& Data)
{
    TArray<int32> Materials;
    Materials.SetNum(Data.Indices.Num() / 3, 0);
    for (const FMeshSection& Section : Data.Sections)
    {
        const int32 Last = LMathLibrary::Min(static_cast<int32>((Section.FirstIndex + Section.IndexCount) / 3), Materials.Num());
        for (int32 Triangle = static_cast<int32>(Section.FirstIndex / 3); Triangle < Last; ++Triangle)
        {
            Materials[Triangle] = Section.Material;
        }
    }
    return Materials;
}
