#include "Assets/Meshes/Libraries/LClusterLevelsLibrary.h"

#include "Assets/Meshes/Libraries/LMeshClustersLibrary.h"
#include "Assets/Meshes/Libraries/LMeshDetailLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"

#include <meshoptimizer.h>

/** About how many clusters are made simpler together: more keep less border, fewer pick their level more finely */
static constexpr size_t GroupSize = 16;

/** Simpler triangles that are more than this share of those before are not worth having */
static constexpr float WorthwhileShare = 0.85f;

/** An error so large that only the wanted count ends a simplification */
static constexpr float AnyError = 1.0e15f;

/** How many bones at most count when a part of a mesh is made simpler: those that move it farthest */
static constexpr int32 MostBones = 8;

/** A triangle lower than this share of its longest side is a needle: the pixels along it fall between its neighbors */
static constexpr float NeedleShare = 0.01f;

/** How often the needles are looked for again after some went */
static constexpr int32 NeedlePasses = 6;

/** Groups with fewer loose pieces than this are not thinned out */
static constexpr int32 FewestLoose = 8;

/** A copy that shows less than this share of the area of loose pieces lets light through a crown of leaves */
static constexpr float KeptArea = 0.9f;

/** How many times its area a loose piece grows to at most, so that a small one never stands in for a far larger one */
static constexpr float MostGrowth = 4.0f;

// A piece whose triangles face one way with at least this share of their area is a blade
static constexpr float BladeShare = 0.7f;

/** How far the picture strays where a normal is off by 1, as a share of the side of the triangles that show it */
static constexpr float ShadeWeight = 1.5f;

/** How far a normal that turns by 1 counts as straying, as a share of a triangle's side */
static constexpr float NormalWeight = 0.5f;

void LClusterLevelsLibrary::Add(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups, MJobSystem* Jobs,
    bool bKeepBorder)
{
    TArray<uint32> Places = LMeshClustersLibrary::GetPlaces(Data);
    TArray<TArray<int32>> Clusters;
    Clusters.SetNum(Data.Sections.Num());
    for (int32 Index = 0; Index < Set.Clusters.Num(); ++Index)
    {
        Clusters[Set.Clusters[Index].Section].Add(Index);
    }

    // Where sections meet, both must keep the border, as each picks its levels alone
    TArray<int32> Owners;
    Owners.SetNum(Data.Vertices.Num(), -1);
    TArray<uint8> Fixed;
    Fixed.SetNum(Data.Vertices.Num(), 0);
    for (const FMeshCluster& Cluster : Set.Clusters)
    {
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
        AddSection(Data, Set, Groups, MoveTemp(Section), Places, Fixed, Jobs, bKeepBorder);
    }
}

void LClusterLevelsLibrary::AddSection(FMeshData& Data, FMeshClusterSet& Set, TArray<FMeshClusterGroup>& Groups,
    TArray<int32> Pending, TArray<uint32>& Places, TArray<uint8>& Fixed, MJobSystem* Jobs, bool bKeepBorder)
{
    // What is one cluster draws without tests, which is faster than any choice between simpler ones
    if (Pending.Num() < 2)
    {
        return;
    }
    while (true)
    {
        TArray<FWork> Works = MakeGroups(Data, Set, Pending, Places);
        const TArray<uint8> Borders = FindBorders(Data, Set, Works, Places, Fixed);
        MJobSystem::RunEach(Jobs, Works.Num(), 1, [&Works, &Data, &Set, &Places, &Borders, bKeepBorder](int32 Index)
        {
            Simplify(Works[Index], Data, Set, Places, Borders, bKeepBorder);
        });

        // What could not be made simpler tries again next time, in another group with another border
        Pending.Clear();
        bool bAny = false;
        for (FWork& Made : Works)
        {
            AddGrown(Made, Data, Places, Fixed);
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
                Level = LMathLibrary::Max(Level, Set.Clusters[Index].Level + 1);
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
                LMeshClustersLibrary::Measure(Cluster, Set, Data);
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

TArray<LClusterLevelsLibrary::FWork> LClusterLevelsLibrary::MakeGroups(const FMeshData& Data, const FMeshClusterSet& Set,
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

TArray<uint8> LClusterLevelsLibrary::FindBorders(const FMeshData& Data, const FMeshClusterSet& Set,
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

void LClusterLevelsLibrary::AddGrown(FWork& Work, FMeshData& Data, TArray<uint32>& Places, TArray<uint8>& Fixed)
{
    const uint32 First = static_cast<uint32>(Data.Vertices.Num());
    for (const FGrown& Grown : Work.Grown)
    {
        FMeshVertex Vertex = Data.Vertices[static_cast<int32>(Grown.Source)];
        Vertex.Position = Grown.Position;
        if (Data.Tangents.Num() == Data.Vertices.Num())
        {
            const FMeshTangent Tangent = Data.Tangents[static_cast<int32>(Grown.Source)];
            Data.Tangents.Add(Tangent);
        }
        if (Data.Weights.Num() == Data.Vertices.Num())
        {
            const FMeshWeights Weights = Data.Weights[static_cast<int32>(Grown.Source)];
            Data.Weights.Add(Weights);
        }
        Data.Vertices.Add(Vertex);
        Places.Add(First + Grown.Place);
        Fixed.Add(0);
    }
    for (uint32& Corner : Work.Corners)
    {
        Corner = Work.Grown.IsEmpty() ? Corner : First + Corner;
    }
}

TArray<LClusterLevelsLibrary::FPiece> LClusterLevelsLibrary::FindLoose(TArrayView<const FMeshVertex> Vertices,
    TArrayView<const uint32> Corners, TArrayView<const uint32> Places, TArrayView<const uint8> Locks)
{
    // Triangles that share a place are of one piece
    TArray<int32> Owners;
    for (int32 Vertex = 0; Vertex < Vertices.Num(); ++Vertex)
    {
        Owners.Add(Vertex);
    }
    const auto FindOwner = [&Owners](int32 Vertex)
    {
        while (Owners[Vertex] != Vertex)
        {
            Owners[Vertex] = Owners[Owners[Vertex]];
            Vertex = Owners[Vertex];
        }
        return Vertex;
    };
    TMap<uint32, int32> Firsts;
    for (int32 Vertex = 0; Vertex < Vertices.Num(); ++Vertex)
    {
        const int32* const First = Firsts.Find(Places[Vertex]);
        if (First == nullptr)
        {
            Firsts.Add(Places[Vertex], Vertex);
        }
        else
        {
            Owners[FindOwner(Vertex)] = FindOwner(*First);
        }
    }
    for (int32 Corner = 0; Corner < Corners.Num(); ++Corner)
    {
        Owners[FindOwner(static_cast<int32>(Corners[Corner]))] = FindOwner(static_cast<int32>(Corners[GetNext(Corner)]));
    }

    TArray<int32> Numbers;
    Numbers.SetNum(Vertices.Num(), -1);
    TArray<FPiece> Pieces;
    for (int32 Corner = 0; Corner < Corners.Num(); Corner += 3)
    {
        int32& Number = Numbers[FindOwner(static_cast<int32>(Corners[Corner]))];
        if (Number == -1)
        {
            Number = Pieces.Num();
            Pieces.Add({});
        }
        FPiece& Piece = Pieces[Number];
        Piece.Triangles.Add(Corner / 3);
        const FVector& A = Vertices[static_cast<int32>(Corners[Corner])].Position;
        const FVector& B = Vertices[static_cast<int32>(Corners[Corner + 1])].Position;
        const FVector& C = Vertices[static_cast<int32>(Corners[Corner + 2])].Position;
        const FVector Out = FVector::CrossProduct(B - A, C - A) * 0.5f;
        const float Area = Out.Length();
        Piece.Area += Area;
        Piece.Facing += Out;
        Piece.Center += (A + B + C) * (Area / 3.0f);
        for (int32 Index = Corner; Index < Corner + 3; ++Index)
        {
            Piece.bLocked = Piece.bLocked || Locks[static_cast<int32>(Corners[Index])] != 0;
        }
    }
    TArray<FPiece> Loose;
    for (FPiece& Piece : Pieces)
    {
        if (Piece.bLocked || Piece.Area <= 0.0f)
        {
            continue;
        }
        Piece.Center = Piece.Center / Piece.Area;

        // Its longest way goes from the corner farthest from the middle to the one farthest from there
        FVector End = Piece.Center;
        FVector Start = Piece.Center;
        for (const bool bEnd : {true, false})
        {
            const FVector From = bEnd ? Piece.Center : End;
            FVector& Farthest = bEnd ? End : Start;
            Farthest = From;
            for (const int32 Triangle : Piece.Triangles)
            {
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const FVector& At = Vertices[static_cast<int32>(Corners[Triangle * 3 + Corner])].Position;
                    Farthest = (At - From).LengthSquared() > (Farthest - From).LengthSquared() ? At : Farthest;
                }
            }
        }
        Piece.Length = (End - Start).Length();
        Piece.Along = (End - Start) / Piece.Length;
        Piece.Across = FindAcross(Piece, Vertices, Corners);

        // A blade with triangles for both of its sides is as wide as one with triangles for one side
        Piece.Width = LMathLibrary::Min(0.5f * (Piece.Area + Piece.Facing.Length()) / Piece.Length, Piece.Length);
        Loose.Add(MoveTemp(Piece));
    }
    return Loose;
}

FVector LClusterLevelsLibrary::FindAcross(const FPiece& Piece, TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners)
{
    // Both sides of a blade count as facing the same way
    FVector Facing;
    for (const int32 Triangle : Piece.Triangles)
    {
        const FVector& A = Vertices[static_cast<int32>(Corners[Triangle * 3])].Position;
        const FVector& B = Vertices[static_cast<int32>(Corners[Triangle * 3 + 1])].Position;
        const FVector& C = Vertices[static_cast<int32>(Corners[Triangle * 3 + 2])].Position;
        const FVector Out = FVector::CrossProduct(B - A, C - A) * 0.5f;
        Facing += FVector::DotProduct(Out, Facing) < 0.0f ? Out * -1.0f : Out;
    }
    return Facing.Length() >= Piece.Area * BladeShare ? FVector::CrossProduct(Facing, Piece.Along).GetSafeNormal() : FVector();
}

bool LClusterLevelsLibrary::Thin(FWork& Work, const FMeshData& Data, TArrayView<const FMeshVertex> Vertices,
    TArrayView<const uint32> Corners, TArrayView<const uint32> Sources, TArrayView<const uint32> Places,
    TArrayView<const FPiece> Loose)
{
    // Neighbors make pairs. The larger one stays, and grows to the area that both had. Nobody tells them apart where they are
    // about as wide as a pixel
    TArray<uint64> Keys;
    TArray<int32> Row;
    for (const FPiece& Piece : Loose)
    {
        Row.Add(Keys.Num());
        Keys.Add(LMeshClustersLibrary::GetPlaceKey(Piece.Center, Data.BoundsMin, Data.BoundsMax));
    }
    Row.StableSort([&Keys](int32 A, int32 B) { return Keys[A] < Keys[B]; });
    TArray<FMeshVertex> Grown;
    TArray<uint32> Simple;
    float Width = 0.0f;
    float Area = 0.0f;
    TMap<uint32, uint32> Locals;
    TMap<uint32, uint32> Firsts;
    for (int32 Index = 0; Index < Row.Num(); Index += 2)
    {
        const FPiece& First = Loose[Row[Index]];
        const FPiece& Second = Loose[Row[LMathLibrary::Min(Index + 1, Row.Num() - 1)]];
        const FPiece& Kept = First.Area >= Second.Area ? First : Second;
        const float Both = &First == &Second ? First.Area : First.Area + Second.Area;

        // A blade of grass gets wider and not taller, and keeps its bend, until it is as wide as long
        const float Growth = LMathLibrary::Min(Both / Kept.Area, MostGrowth);
        const float Wider = LMathLibrary::Min(Growth, Kept.Length / Kept.Width);
        const float Larger = LMathLibrary::Sqrt(Growth / Wider);
        Width += LMathLibrary::Max(First.Width, Second.Width) * Both;
        Area += Both;
        Locals.Clear();
        Firsts.Clear();
        for (const int32 Triangle : Kept.Triangles)
        {
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                const uint32 Vertex = Corners[Triangle * 3 + Corner];
                const uint32* const Known = Locals.Find(Vertex);
                const uint32 Local = Known != nullptr ? *Known : static_cast<uint32>(Grown.Num());
                if (Known == nullptr)
                {
                    Locals.Add(Vertex, Local);
                    const uint32 Place = Places[static_cast<int32>(Vertex)];
                    const uint32* const Shared = Firsts.Find(Place);
                    FGrown Made;
                    Made.Source = Sources[static_cast<int32>(Vertex)];
                    Made.Place = Shared != nullptr ? *Shared : Local;
                    if (Shared == nullptr)
                    {
                        Firsts.Add(Place, Local);
                    }

                    // The box of the mesh stays as it is
                    FMeshVertex Moved = Vertices[static_cast<int32>(Vertex)];
                    const FVector Away = Moved.Position - Kept.Center;
                    const FVector Beside = Kept.Across.IsNearlyZero() ? Away - Kept.Along * FVector::DotProduct(Away, Kept.Along)
                                                                      : Kept.Across * FVector::DotProduct(Away, Kept.Across);
                    Moved.Position = Kept.Center + (Away + Beside * (Wider - 1.0f)) * Larger;
                    Moved.Position = FVector::Max(Data.BoundsMin, FVector::Min(Data.BoundsMax, Moved.Position));
                    Made.Position = Moved.Position;
                    Work.Grown.Add(Made);
                    Grown.Add(Moved);
                }
                Simple.Add(Local);
            }
        }
    }
    TArray<int32> Counts;
    TArray<uint32> Ordered = LMeshClustersLibrary::Order(Grown, Simple, LMeshClustersLibrary::SmallCluster, Counts);
    if (!IsWorthwhile(Work, Corners.Num(), Simple.Num(), Counts.Num()))
    {
        Work.Grown.Clear();
        return false;
    }
    Work.Error = 0.5f * Width / Area;
    Work.Corners = MoveTemp(Ordered);
    Work.Counts = MoveTemp(Counts);
    return true;
}

bool LClusterLevelsLibrary::IsWorthwhile(const FWork& Work, int32 Before, int32 After, int32 Clusters)
{
    const bool bFewer = Clusters < Work.Clusters.Num() || (Clusters == 1 && Work.Clusters.Num() == 1);
    return After > 0 && bFewer && static_cast<float>(After) <= static_cast<float>(Before) * WorthwhileShare;
}

void LClusterLevelsLibrary::Simplify(FWork& Work, const FMeshData& Data, const FMeshClusterSet& Set,
    TArrayView<const uint32> Places, TArrayView<const uint8> Borders, bool bKeepBorder)
{
    // A small mesh of its own, so that the time does not grow with the size of the whole one
    TArray<FMeshVertex> Vertices;
    TArray<uint32> Sources;
    TArray<uint8> Locks;
    TArray<uint32> LocalPlaces;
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
                LocalPlaces.Add(Places[static_cast<int32>(Source)]);
                Locks.Add(Borders[static_cast<int32>(Source)] != 0 ? meshopt_SimplifyVertex_Lock : 0);
            }
            Corners.Add(Local);
        }
    }

    // What is made of many loose pieces, such as the leaves of a crown, has no side to give up without losing area
    const TArray<FPiece> Loose = FindLoose(Vertices, Corners, LocalPlaces, Locks);
    int32 LooseTriangles = 0;
    for (const FPiece& Piece : Loose)
    {
        LooseTriangles += Piece.Triangles.Num();
    }
    const bool bLoose = Loose.Num() >= FewestLoose && LooseTriangles == Corners.Num() / 3;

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
        TextureArea += static_cast<double>(LMathLibrary::Abs(U.X * V.Y - U.Y * V.X));
        for (const FMeshVertex* const Vertex : {&A, &B, &C})
        {
            Min = FVector::Min(Min, Vertex->Position);
            Max = FVector::Max(Max, Vertex->Position);
        }
    }
    const FVector Size = Max - Min;
    const float Extent = LMathLibrary::Max(LMathLibrary::Max(Size.X, LMathLibrary::Max(Size.Y, Size.Z)), 1.0e-6f);
    const float Side = LMathLibrary::Sqrt(static_cast<float>(Area) / static_cast<float>(Corners.Num() / 3));
    const float Normal = NormalWeight * Side / Extent;
    const float Texture =
        TextureArea > 0.0 ? LMathLibrary::Sqrt(static_cast<float>(Area / TextureArea)) / Extent : 0.0f;
    TArray<float> Weights;
    Weights.Append({Normal, Normal, Normal, Texture, Texture});
    const TArray<FBend> Bends = FindBends(Data, Sources);
    for (const FBend& Bend : Bends)
    {
        Weights.Add(Bend.Reach / Extent);
    }
    const TArray<float> Attributes = GetAttributes(Data, Vertices, Sources, Bends);

    // First with every seam and hard edge kept, then without when they leave too little to save
    TArray<uint32> Simple;
    size_t Count = 0;
    // Its options for even triangles would count what slides along flat ground as straying; needles are turned instead
    const uint32 Always = static_cast<uint32>(meshopt_SimplifyErrorAbsolute);
    const uint32 Kept = bKeepBorder ? static_cast<uint32>(meshopt_SimplifyLockBorder) : 0u;
    for (const uint32 Options : {0u, static_cast<uint32>(meshopt_SimplifyPermissive)})
    {
        Simple.SetNum(Corners.Num());
        Count = meshopt_simplifyWithAttributes(Simple.GetData(), Corners.GetData(),
            static_cast<size_t>(Corners.Num()), &Vertices[0].Position.X, static_cast<size_t>(Vertices.Num()),
            sizeof(FMeshVertex), Attributes.GetData(), static_cast<size_t>(Weights.Num()) * sizeof(float), Weights.GetData(),
            static_cast<size_t>(Weights.Num()), Locks.GetData(),
            static_cast<size_t>(Corners.Num() / 6 * 3), AnyError, Always | Kept | Options, &Work.Error);
        if (static_cast<float>(Count) <= static_cast<float>(Corners.Num()) * WorthwhileShare)
        {
            break;
        }
    }
    Simple.SetNum(static_cast<int32>(Count));
    if (bLoose && (Count == 0 || GetArea(Vertices, Simple) < GetArea(Vertices, Corners) * KeptArea)
        && Thin(Work, Data, Vertices, Corners, Sources, LocalPlaces, Loose))
    {
        return;
    }
    if (Count == 0 || static_cast<float>(Count) > static_cast<float>(Corners.Num()) * WorthwhileShare)
    {
        return;
    }
    TurnNeedles(Vertices, Simple);

    // What light shows of a rough surface goes with its corners, also where the surface itself hardly moves
    const float SimpleSide = Side * LMathLibrary::Sqrt(static_cast<float>(Corners.Num()) / static_cast<float>(Count));
    const float Shade = ShadeWeight * SimpleSide * GetLostTurn(Vertices, Corners, Simple);
    Work.Error = LMathLibrary::Sqrt(Work.Error * Work.Error + Shade * Shade);
    TArray<int32> Counts;
    TArray<uint32> Ordered = LMeshClustersLibrary::Order(Vertices, Simple, LMeshClustersLibrary::SmallCluster, Counts);
    if (!IsWorthwhile(Work, Corners.Num(), Simple.Num(), Counts.Num()))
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

TArray<LClusterLevelsLibrary::FBend> LClusterLevelsLibrary::FindBends(const FMeshData& Data, TArrayView<const uint32> Sources)
{
    TArray<FBend> Bends;
    if (Data.Weights.Num() != Data.Vertices.Num())
    {
        return Bends;
    }
    TMap<int32, int32> Places;
    for (const uint32 Source : Sources)
    {
        const FMeshWeights& Weights = Data.Weights[static_cast<int32>(Source)];
        for (int32 Index = 0; Index < FMeshWeights::MaxBones && Weights.Weights[Index] != 0; ++Index)
        {
            const int32 Bone = Weights.Bones[Index];
            if (!Data.Bones.IsValidIndex(Bone))
            {
                continue;
            }
            const int32* const Known = Places.Find(Bone);
            const int32 Place = Known != nullptr ? *Known : Bends.Num();
            if (Known == nullptr)
            {
                const FMatrix44 Bind = Data.Bones[Bone].InverseBind.GetAffineInverse();
                Places.Add(Bone, Place);
                Bends.Add({});
                Bends[Place].Bone = Bone;
                Bends[Place].Joint = FVector(Bind.M[3][0], Bind.M[3][1], Bind.M[3][2]);
            }
            FBend& Bend = Bends[Place];
            const float Share = static_cast<float>(Weights.Weights[Index]) / static_cast<float>(FMeshWeights::Whole);
            Bend.Share += Share;
            Bend.Reach += Share * (Data.Vertices[static_cast<int32>(Source)].Position - Bend.Joint).Length();
        }
    }
    Bends.Sort(
        [](const FBend& Left, const FBend& Right)
        {
            return Left.Reach != Right.Reach ? Left.Reach > Right.Reach : Left.Bone < Right.Bone;
        });
    Bends.SetNum(LMathLibrary::Min(Bends.Num(), MostBones));
    for (FBend& Bend : Bends)
    {
        Bend.Reach /= Bend.Share;
    }
    return Bends;
}

TArray<float> LClusterLevelsLibrary::GetAttributes(const FMeshData& Data, TArrayView<const FMeshVertex> Vertices,
    TArrayView<const uint32> Sources, TArrayView<const FBend> Bends)
{
    TArray<float> Attributes;
    for (int32 Vertex = 0; Vertex < Vertices.Num(); ++Vertex)
    {
        const FMeshVertex& At = Vertices[Vertex];
        Attributes.Append({At.Normal.X, At.Normal.Y, At.Normal.Z, At.TextureCoordinate.X, At.TextureCoordinate.Y});
        for (const FBend& Bend : Bends)
        {
            const FMeshWeights& Weights = Data.Weights[static_cast<int32>(Sources[Vertex])];
            float Share = 0.0f;
            for (int32 Index = 0; Index < FMeshWeights::MaxBones; ++Index)
            {
                Share += Weights.Bones[Index] == Bend.Bone ? static_cast<float>(Weights.Weights[Index]) : 0.0f;
            }
            Attributes.Add(Share / static_cast<float>(FMeshWeights::Whole));
        }
    }
    return Attributes;
}

float LClusterLevelsLibrary::GetLostTurn(TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners, TArrayView<const uint32> Simple)
{
    // By corner, the normals of those around it. Each comes once with a side that leaves it and once with one that
    // arrives, so where the two differ it lies on an open edge
    struct FAround final
    {
        FVector Normals;
        int32 Count = 0;
        int64 Balance = 0;
        bool bKept = false;
    };
    TArray<FAround> Arounds;
    Arounds.SetNum(Vertices.Num());
    for (int32 Corner = 0; Corner < Corners.Num(); ++Corner)
    {
        const int32 From = static_cast<int32>(Corners[Corner]);
        const int32 To = static_cast<int32>(Corners[GetNext(Corner)]);
        Arounds[From].Normals += Vertices[To].Normal;
        ++Arounds[From].Count;
        Arounds[From].Balance += To + 1;
        Arounds[To].Balance -= From + 1;
    }
    for (const uint32 Corner : Simple)
    {
        Arounds[static_cast<int32>(Corner)].bKept = true;
    }
    float Sum = 0.0f;
    int32 Count = 0;
    for (int32 Vertex = 0; Vertex < Vertices.Num(); ++Vertex)
    {
        const FAround& Around = Arounds[Vertex];
        if (!Around.bKept && Around.Count > 0 && Around.Balance == 0)
        {
            Sum += (Vertices[Vertex].Normal - Around.Normals / static_cast<float>(Around.Count)).LengthSquared();
            ++Count;
        }
    }
    return Count > 0 ? LMathLibrary::Sqrt(Sum / static_cast<float>(Count)) : 0.0f;
}

void LClusterLevelsLibrary::TurnNeedles(TArrayView<const FMeshVertex> Vertices, TArray<uint32>& Corners)
{
    const auto At = [&Vertices, &Corners](int32 Corner)
    {
        return Vertices[static_cast<int32>(Corners[Corner])].Position;
    };
    const auto GetKey = [](uint32 From, uint32 To)
    {
        return static_cast<uint64>(From) << 32 | To;
    };
    TMap<uint64, int32> Sides;
    TArray<uint8> Turned;
    for (int32 Pass = 0; Pass < NeedlePasses; ++Pass)
    {
        // The longest side of every needle, by its first corner
        TArray<int32> Needles;
        for (int32 First = 0; First < Corners.Num(); First += 3)
        {
            int32 Side = First;
            for (int32 Corner = First + 1; Corner < First + 3; ++Corner)
            {
                const bool bLonger = (At(GetNext(Corner)) - At(Corner)).LengthSquared() > (At(GetNext(Side)) - At(Side)).LengthSquared();
                Side = bLonger ? Corner : Side;
            }
            if (GetHeightShare(At(First), At(First + 1), At(First + 2)) < NeedleShare)
            {
                Needles.Add(Side);
            }
        }
        if (Needles.IsEmpty())
        {
            return;
        }
        Sides.Clear();
        for (int32 Corner = 0; Corner < Corners.Num(); ++Corner)
        {
            Sides.FindOrAdd(GetKey(Corners[Corner], Corners[GetNext(Corner)])) = Corner;
        }
        Turned.Clear();
        Turned.SetNum(Corners.Num() / 3, 0);
        bool bAny = false;
        for (const int32 Side : Needles)
        {
            // The triangle beyond the long side takes the needle's tip, and both share the way from it to the far corner
            const int32* const Known = Sides.Find(GetKey(Corners[GetNext(Side)], Corners[Side]));
            if (Known == nullptr || Turned[Side / 3] != 0 || Turned[*Known / 3] != 0)
            {
                continue;
            }
            const int32 Other = *Known;
            const uint32 Start = Corners[Side];
            const uint32 End = Corners[GetNext(Side)];
            const uint32 Tip = Corners[GetNext(GetNext(Side))];
            const uint32 Far = Corners[GetNext(GetNext(Other))];
            const FVector StartAt = At(Side);
            const FVector EndAt = At(GetNext(Side));
            const FVector TipAt = At(GetNext(GetNext(Side)));
            const FVector FarAt = At(GetNext(GetNext(Other)));
            const FVector Out = FVector::CrossProduct(StartAt - EndAt, FarAt - EndAt);
            const FVector First = FVector::CrossProduct(TipAt - FarAt, StartAt - FarAt);
            const FVector Second = FVector::CrossProduct(EndAt - FarAt, TipAt - FarAt);
            const float Before = LMathLibrary::Min(GetHeightShare(StartAt, EndAt, TipAt), GetHeightShare(EndAt, StartAt, FarAt));
            const float After = LMathLibrary::Min(GetHeightShare(FarAt, TipAt, StartAt), GetHeightShare(FarAt, EndAt, TipAt));
            const bool bKnown = Sides.Find(GetKey(Tip, Far)) != nullptr || Sides.Find(GetKey(Far, Tip)) != nullptr;
            if (bKnown || After <= Before || FVector::DotProduct(Out, First) <= 0.0f || FVector::DotProduct(Out, Second) <= 0.0f)
            {
                continue;
            }
            const uint32 Made[6] = {Far, Tip, Start, Far, End, Tip};
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                Corners[Side / 3 * 3 + Corner] = Made[Corner];
                Corners[Other / 3 * 3 + Corner] = Made[3 + Corner];
            }
            Turned[Side / 3] = 1;
            Turned[Other / 3] = 1;
            bAny = true;
        }
        if (!bAny)
        {
            return;
        }
    }
}

float LClusterLevelsLibrary::GetArea(TArrayView<const FMeshVertex> Vertices, TArrayView<const uint32> Corners)
{
    float Area = 0.0f;
    for (int32 Corner = 0; Corner < Corners.Num(); Corner += 3)
    {
        const FVector& A = Vertices[static_cast<int32>(Corners[Corner])].Position;
        const FVector& B = Vertices[static_cast<int32>(Corners[Corner + 1])].Position;
        const FVector& C = Vertices[static_cast<int32>(Corners[Corner + 2])].Position;
        Area += FVector::CrossProduct(B - A, C - A).Length() * 0.5f;
    }
    return Area;
}

int32 LClusterLevelsLibrary::GetNext(int32 Corner)
{
    return Corner % 3 == 2 ? Corner - 2 : Corner + 1;
}

float LClusterLevelsLibrary::GetHeightShare(const FVector& A, const FVector& B, const FVector& C)
{
    const float Longest = LMathLibrary::Max((B - A).LengthSquared(), LMathLibrary::Max((C - B).LengthSquared(), (A - C).LengthSquared()));
    return Longest > 0.0f ? FVector::CrossProduct(B - A, C - A).Length() / Longest : 0.0f;
}

FMeshClusterGroup LClusterLevelsLibrary::MakeGroup(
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
        LMeshDetailLibrary::Enclose(Group.Center, Group.Radius, Center, Radius);
        Group.Error = LMathLibrary::Max(Group.Error, Cluster.Error);
        Group.Section = Cluster.Section;
    }

    // Each copy strays from the one before, but in other places and directions, so the errors add up as squares do.
    // Added in full they came out two to three times the distance measured. A copy never strays less than its source
    Group.Error = LMathLibrary::Max(Group.Error, LMathLibrary::Sqrt(Group.Error * Group.Error + Work.Error * Work.Error));
    return Group;
}
