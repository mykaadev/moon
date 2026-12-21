#include "Partition/Library/FClusterLevels.h"

#include "Jobs/MJobSystem.h"
#include "Partition/Library/FMeshClusters.h"

#include <meshoptimizer.h>

/** About how many clusters are made simpler together: more keep less border, fewer pick their level more finely */
static constexpr size_t GroupSize = 16;

/** Simpler triangles that are more than this share of those before are not worth having */
static constexpr float WorthwhileShare = 0.85f;

/** An error so large that only the wanted count ends a simplification */
static constexpr float AnyError = 1.0e15f;

/** The numbers of a corner that a simpler surface keeps: its normal and its texture coordinate */
static constexpr size_t AttributeCount = 5;

/** How far a normal that turns by 1 counts as straying, as a share of a triangle's side */
static constexpr float NormalWeight = 0.5f;

/** How much larger than what it holds a group's sphere is, so that rounding leaves nothing out */
static constexpr float SphereMargin = 1.0001f;

void FClusterLevels::Add(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups, MJobSystem* Jobs)
{
    const TArray<uint32> Places = FMeshClusters::GetPlaces(Data);
    TArray<TArray<int32>> Clusters;
    Clusters.SetNum(Data.Sections.Num());
    for (int32 Index = 0; Index < Set.Clusters.Num(); ++Index)
    {
        const int32 Section = Set.Clusters[Index].Section;
        if (CanSimplify(Data, Data.Sections[Section]))
        {
            Clusters[Section].Add(Index);
        }
    }

    // Where sections meet, both must keep the border, as each picks its levels alone
    TArray<int32> Owners;
    Owners.SetNum(Data.Vertices.Num(), -1);
    TArray<uint8> Fixed;
    Fixed.SetNum(Data.Vertices.Num(), 0);
    for (const FMeshCluster& Cluster : Set.Clusters)
    {
        if (Data.Sections[Cluster.Section].Lod > 0)
        {
            continue;
        }
        for (int32 Corner = 0; Corner < Cluster.TriangleCount * 3; ++Corner)
        {
            const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Corner / 3];
            const int32 Place = static_cast<int32>(Places[static_cast<int32>(Data.Indices[Triangle * 3 + Corner % 3])]);
            Fixed[Place] = Owners[Place] != -1 && Owners[Place] != Cluster.Section ? 1 : Fixed[Place];
            Owners[Place] = Cluster.Section;
        }
    }
    for (TArray<int32>& Section : Clusters)
    {
        AddSection(Data, Set, Groups, MoveTemp(Section), Places, Fixed, Jobs);
    }
}

bool FClusterLevels::CanSimplify(const FMeshData& Data, const FMeshSection& Section)
{
    const auto IsMasked = [&Data](const FMeshSection& Tested)
    {
        return Data.Materials.IsValidIndex(Tested.Material) && Data.Materials[Tested.Material].AlphaCutoff > 0.0f;
    };
    if (Section.Lod > 0 || IsMasked(Section))
    {
        return false;
    }

    // A mesh with levels of its own shows either those or these, so all of its sections must have these
    bool bLevels = false;
    bool bMasked = false;
    for (const FMeshSection& Other : Data.Sections)
    {
        bLevels = bLevels || Other.Lod > 0;
        bMasked = bMasked || (Other.Lod <= 0 && IsMasked(Other));
    }
    return !(bLevels && bMasked);
}

void FClusterLevels::AddSection(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups,
    TArray<int32> Pending, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed, MJobSystem* Jobs)
{
    while (Pending.Num() > 1)
    {
        TArray<FWork> Works = MakeGroups(Data, Set, Pending, Places);
        const TArray<uint8> Borders = FindBorders(Data, Set, Works, Places, Fixed);
        const FJobWork Work = [&Works, &Data, &Set, &Borders](int32 Begin, int32 End, int32)
        {
            for (int32 Index = Begin; Index < End; ++Index)
            {
                Simplify(Works[Index], Data, Set, Borders);
            }
        };
        if (Jobs != nullptr)
        {
            Jobs->ParallelFor(Works.Num(), 1, Work);
        }
        else
        {
            Work(0, Works.Num(), 0);
        }

        // What could not be made simpler tries again next time, in another group with another border
        Pending.Clear();
        bool bAny = false;
        for (const FWork& Made : Works)
        {
            if (Made.Counts.IsEmpty())
            {
                Pending.Append(Made.Clusters);
                continue;
            }
            bAny = true;
            const int32 Group = Groups.Num();
            Groups.Add(MakeGroup(Made, Set, Groups));
            int32 Level = 0;
            for (const int32 Index : Made.Clusters)
            {
                Set.Clusters[Index].Parent = Group;
                Level = FMath::Max(Level, Set.Clusters[Index].Level + 1);
            }
            int32 Triangle = Data.Indices.Num() / 3;
            Data.Indices.Append(Made.Corners);
            for (const int32 Count : Made.Counts)
            {
                FMeshCluster Cluster;
                Cluster.FirstTriangle = Set.Triangles.Num();
                Cluster.TriangleCount = Count;
                Cluster.Section = Groups[Group].Section;
                Cluster.Error = Groups[Group].Error;
                Cluster.Level = Level;
                Cluster.Group = Group;
                for (int32 Index = 0; Index < Count; ++Index)
                {
                    Set.Triangles.Add(Triangle++);
                }
                FMeshClusters::Measure(Cluster, Set, Data);
                Pending.Add(Set.Clusters.Num());
                Set.Clusters.Add(Cluster);
            }
        }
        if (!bAny)
        {
            break;
        }
    }
}

TArray<FClusterLevels::FWork> FClusterLevels::MakeGroups(const FMeshData& Data, const FMeshClusterSet& Set,
    TArrayView<const int32> Pending, TArrayView<const uint32> Places)
{
    // Named by place, so that clusters on both sides of a seam count as side by side
    TArray<uint32> Corners;
    TArray<uint32> Counts;
    for (const int32 Index : Pending)
    {
        const FMeshCluster& Cluster = Set.Clusters[Index];
        for (int32 Corner = 0; Corner < Cluster.TriangleCount * 3; ++Corner)
        {
            const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Corner / 3];
            Corners.Add(Places[static_cast<int32>(Data.Indices[Triangle * 3 + Corner % 3])]);
        }
        Counts.Add(static_cast<uint32>(Cluster.TriangleCount * 3));
    }
    TArray<uint32> Parts;
    Parts.SetNum(Pending.Num());
    const size_t PartCount = meshopt_partitionClusters(Parts.GetData(), Corners.GetData(),
        static_cast<size_t>(Corners.Num()), Counts.GetData(), static_cast<size_t>(Counts.Num()),
        &Data.Vertices[0].Position.X, static_cast<size_t>(Data.Vertices.Num()), sizeof(FMeshVertex), GroupSize);
    TArray<FWork> Works;
    Works.SetNum(static_cast<int32>(PartCount));
    for (int32 Index = 0; Index < Pending.Num(); ++Index)
    {
        Works[static_cast<int32>(Parts[Index])].Clusters.Add(Pending[Index]);
    }
    return Works;
}

TArray<uint8> FClusterLevels::FindBorders(const FMeshData& Data, const FMeshClusterSet& Set,
    TArrayView<const FWork> Works, TArrayView<const uint32> Places, TArrayView<const uint8> Fixed)
{
    TArray<int32> Owners;
    Owners.SetNum(Data.Vertices.Num(), -1);
    TArray<uint8> Borders;
    Borders.Append(Fixed.GetData(), Fixed.Num());
    for (int32 Work = 0; Work < Works.Num(); ++Work)
    {
        for (const int32 Index : Works[Work].Clusters)
        {
            const FMeshCluster& Cluster = Set.Clusters[Index];
            for (int32 Corner = 0; Corner < Cluster.TriangleCount * 3; ++Corner)
            {
                const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Corner / 3];
                const int32 Vertex = static_cast<int32>(Data.Indices[Triangle * 3 + Corner % 3]);
                const int32 Place = static_cast<int32>(Places[Vertex]);
                Borders[Place] = Owners[Place] != -1 && Owners[Place] != Work ? 1 : Borders[Place];
                Owners[Place] = Work;
            }
        }
    }

    // Corners split by a seam stay together
    for (int32 Vertex = 0; Vertex < Borders.Num(); ++Vertex)
    {
        Borders[Vertex] = Borders[static_cast<int32>(Places[Vertex])];
    }
    return Borders;
}

void FClusterLevels::Simplify(
    FWork& Work, const FMeshData& Data, const FMeshClusterSet& Set, TArrayView<const uint8> Borders)
{
    // A small mesh of its own, so that the time does not grow with the size of the whole one
    TArray<FMeshVertex> Vertices;
    TArray<uint32> Sources;
    TArray<uint8> Locks;
    TArray<uint32> Corners;
    TMap<uint32, uint32> Locals;
    for (const int32 Index : Work.Clusters)
    {
        const FMeshCluster& Cluster = Set.Clusters[Index];
        for (int32 Corner = 0; Corner < Cluster.TriangleCount * 3; ++Corner)
        {
            const int32 Triangle = Set.Triangles[Cluster.FirstTriangle + Corner / 3];
            const uint32 Source = Data.Indices[Triangle * 3 + Corner % 3];
            const uint32* const Known = Locals.Find(Source);
            const uint32 Local = Known != nullptr ? *Known : static_cast<uint32>(Vertices.Num());
            if (Known == nullptr)
            {
                Locals.Add(Source, Local);
                Sources.Add(Source);
                Vertices.Add(Data.Vertices[static_cast<int32>(Source)]);
                Locks.Add(Borders[static_cast<int32>(Source)] != 0 ? meshopt_SimplifyVertex_Lock : 0);
            }
            Corners.Add(Local);
        }
    }

    // A turned normal and a shifted texture stray too: as far as they move what a triangle shows
    double Area = 0.0;
    double TextureArea = 0.0;
    FVector Min = Vertices[0].Position;
    FVector Max = Min;
    for (int32 Corner = 0; Corner < Corners.Num(); Corner += 3)
    {
        const FMeshVertex& A = Vertices[static_cast<int32>(Corners[Corner])];
        const FMeshVertex& B = Vertices[static_cast<int32>(Corners[Corner + 1])];
        const FMeshVertex& C = Vertices[static_cast<int32>(Corners[Corner + 2])];
        Area += static_cast<double>(FVector::CrossProduct(B.Position - A.Position, C.Position - A.Position).Length());
        const FVector2 U = B.TextureCoordinate - A.TextureCoordinate;
        const FVector2 V = C.TextureCoordinate - A.TextureCoordinate;
        TextureArea += static_cast<double>(FMath::Abs(U.X * V.Y - U.Y * V.X));
        for (const FMeshVertex* const Vertex : {&A, &B, &C})
        {
            Min = FVector::Min(Min, Vertex->Position);
            Max = FVector::Max(Max, Vertex->Position);
        }
    }
    const FVector Size = Max - Min;
    const float Extent = FMath::Max(FMath::Max(Size.X, FMath::Max(Size.Y, Size.Z)), 1.0e-6f);
    const float Side = FMath::Sqrt(static_cast<float>(Area) / static_cast<float>(Corners.Num() / 3));
    const float Normal = NormalWeight * Side / Extent;
    const float Texture =
        TextureArea > 0.0 ? FMath::Sqrt(static_cast<float>(Area / TextureArea)) / Extent : 0.0f;
    const float Weights[AttributeCount] = {Normal, Normal, Normal, Texture, Texture};

    // First with every seam and hard edge kept, then without when they leave too little to save
    TArray<uint32> Simple;
    size_t Count = 0;
    for (const uint32 Options : {0u, static_cast<uint32>(meshopt_SimplifyPermissive)})
    {
        Simple.SetNum(Corners.Num());
        Count = meshopt_simplifyWithAttributes(Simple.GetData(), Corners.GetData(),
            static_cast<size_t>(Corners.Num()), &Vertices[0].Position.X, static_cast<size_t>(Vertices.Num()),
            sizeof(FMeshVertex), &Vertices[0].Normal.X, sizeof(FMeshVertex), Weights, AttributeCount, Locks.GetData(),
            static_cast<size_t>(Corners.Num() / 6 * 3), AnyError, meshopt_SimplifyErrorAbsolute | Options, &Work.Error);
        if (static_cast<float>(Count) <= static_cast<float>(Corners.Num()) * WorthwhileShare)
        {
            break;
        }
    }
    if (Count == 0 || static_cast<float>(Count) > static_cast<float>(Corners.Num()) * WorthwhileShare)
    {
        return;
    }
    Simple.SetNum(static_cast<int32>(Count));
    TArray<int32> Counts;
    TArray<uint32> Ordered = FMeshClusters::Order(Vertices, Simple, FMeshClusters::SmallCluster, Counts);
    if (Counts.Num() >= Work.Clusters.Num())
    {
        return;
    }
    for (uint32& Corner : Ordered)
    {
        Corner = Sources[static_cast<int32>(Corner)];
    }
    Work.Corners = MoveTemp(Ordered);
    Work.Counts = MoveTemp(Counts);
}

FMeshClusterGroup FClusterLevels::MakeGroup(
    const FWork& Work, const FMeshClusterSet& Set, TArrayView<const FMeshClusterGroup> Groups)
{
    // Seen from anywhere, the sphere is at least as near as those before it, so a group never shows its simpler
    // copy while one of theirs still shows the finer one
    FMeshClusterGroup Group;
    for (const int32 Index : Work.Clusters)
    {
        const FMeshCluster& Cluster = Set.Clusters[Index];
        const bool bFull = Cluster.Group == -1;
        const FVector Center = bFull ? Cluster.Center : Groups[Cluster.Group].Center;
        const float Radius = bFull ? Cluster.Radius : Groups[Cluster.Group].Radius;
        if (Group.Section == -1)
        {
            Group.Center = Center;
            Group.Radius = Radius;
        }

        // The smallest sphere around both: from the far side of one to the far side of the other
        const FVector Way = Center - Group.Center;
        const float Distance = Way.Length();
        if (Distance + Radius > Group.Radius)
        {
            const float Whole = FMath::Max((Distance + Radius + Group.Radius) * 0.5f, Radius);
            Group.Center += Distance > 0.0f ? Way * ((Whole - Group.Radius) / Distance) : FVector::Zero();
            Group.Radius = Whole * SphereMargin;
        }
        Group.Error = FMath::Max(Group.Error, Cluster.Error);
        Group.Section = Cluster.Section;
    }

    // Each copy strays from the one before, but in other places and directions, so the errors add up as squares do.
    // Added in full they came out two to three times the distance measured. A copy never strays less than its source
    Group.Error = FMath::Max(Group.Error, FMath::Sqrt(Group.Error * Group.Error + Work.Error * Work.Error));
    return Group;
}
