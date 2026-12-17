#include "Meshes/Library/FMeshes.h"

#include "Profiling/MTraceScope.h"

// The most triangles a leaf of the tree of boxes holds
static constexpr int32 MostLeafTriangles = 4;

// The most simpler levels of detail a mesh has, named _LOD1 to _LOD7
static constexpr int32 MostSimplerLods = 7;

// The most corners of one level of detail that its error estimate measures; larger levels measure every so many corners
static constexpr int32 MostErrorSamples = 4096;

// Room for the boxes a raycast still has to visit: halving at each level keeps the tree below 32 levels, and the walk
// holds at most one box more than the depth
static constexpr int32 MostTreeDepth = 64;

// How many steps a ball has around it, and half as many from its bottom to its top
static constexpr int32 BallSteps = 96;

// The squared sine of the angle at a triangle's first corner below which it counts as a line
static constexpr float FlatTriangle = 1.0e-6f;

void FMeshes::Finish(FMeshData& Data)
{
    ENGINE_TRACE_SCOPE("Meshes.Finish");
    Data.BvhNodes.Clear();
    Data.BvhTriangles = GetFullTriangles(Data);
    if (Data.BvhTriangles.IsEmpty())
    {
        Data.BoundsMin = FVector::Zero();
        Data.BoundsMax = FVector::Zero();
        FinishParts(Data);
        return;
    }
    BuildBvh(Data);
    Data.BoundsMin = Data.BvhNodes[0].Min;
    Data.BoundsMax = Data.BvhNodes[0].Max;
    FinishParts(Data);
    EstimateLodErrors(Data);
}

FMeshData FMeshes::MakeBall(float Radius)
{
    // Rings of corners from the top down, the first corner of each again at its end, where the image ends
    static constexpr int32 Rings = BallSteps / 2;
    FMeshData Data;
    for (int32 Ring = 0; Ring <= Rings; ++Ring)
    {
        const float Down = static_cast<float>(Ring) / static_cast<float>(Rings);
        for (int32 Step = 0; Step <= BallSteps; ++Step)
        {
            const float Around = static_cast<float>(Step) / static_cast<float>(BallSteps);
            const float Angle = Around * 2.0f * FMath::Pi;
            const float Wide = FMath::Sin(Down * FMath::Pi);
            FMeshVertex Vertex;
            Vertex.Normal = FVector(Wide * FMath::Cos(Angle), Wide * FMath::Sin(Angle), FMath::Cos(Down * FMath::Pi));
            Vertex.Position = Vertex.Normal * Radius + FVector::Up() * Radius;
            Vertex.TextureCoordinate = FVector2(Around, Down);
            Data.Vertices.Add(Vertex);
        }
    }
    for (int32 Ring = 0; Ring < Rings; ++Ring)
    {
        for (int32 Step = 0; Step < BallSteps; ++Step)
        {
            // At the top and the bottom one of the two triangles has no size
            const uint32 Above = static_cast<uint32>(Ring * (BallSteps + 1) + Step);
            const uint32 Below = Above + static_cast<uint32>(BallSteps + 1);
            if (Ring > 0)
            {
                Data.Indices.Append({Above, Above + 1, Below + 1});
            }
            if (Ring + 1 < Rings)
            {
                Data.Indices.Append({Above, Below + 1, Below});
            }
        }
    }
    Data.Materials.Add(FMeshMaterial());
    FMeshSection Section;
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Sections.Add(Section);
    Finish(Data);
    return Data;
}

void FMeshes::BuildBvh(FMeshData& Data)
{
    TArray<FVector> Centers;
    Centers.SetNum(Data.Indices.Num() / 3);
    for (const int32 Triangle : Data.BvhTriangles)
    {
        Centers[Triangle] =
            (GetCorner(Data, Triangle, 0) + GetCorner(Data, Triangle, 1) + GetCorner(Data, Triangle, 2)) / 3.0f;
    }

    // Each box splits its triangles in half at the middle one along its longest side, until a few are left
    struct FPending final
    {
        /** The box among the tree's nodes */
        int32 Node = 0;

        /** Its first triangle among BvhTriangles */
        int32 Begin = 0;

        /** One past its last triangle among BvhTriangles */
        int32 End = 0;
    };
    TArray<FPending> Pending;
    Data.BvhNodes.Add(FMeshBvhNode());
    FPending Root;
    Root.Node = 0;
    Root.Begin = 0;
    Root.End = Data.BvhTriangles.Num();
    Pending.Add(Root);
    while (!Pending.IsEmpty())
    {
        const FPending Next = Pending.Pop();
        const int32 Axis = FitBvhNode(Data, Centers, Next.Node, Next.Begin, Next.End);
        const int32 Count = Next.End - Next.Begin;
        if (Count <= MostLeafTriangles)
        {
            Data.BvhNodes[Next.Node].FirstOrChild = Next.Begin;
            Data.BvhNodes[Next.Node].Count = Count;
            continue;
        }
        const int32 Middle = Next.Begin + Count / 2;
        Data.BvhTriangles.SelectNth(Next.Begin, Middle, Next.End,
            [&Centers, Axis](int32 Left, int32 Right)
        {
            return Centers[Left][Axis] < Centers[Right][Axis];
        });
        const int32 Child = Data.BvhNodes.Num();
        Data.BvhNodes.Add(FMeshBvhNode());
        Data.BvhNodes.Add(FMeshBvhNode());
        Data.BvhNodes[Next.Node].FirstOrChild = Child;
        Data.BvhNodes[Next.Node].Count = 0;
        FPending Front;
        Front.Node = Child;
        Front.Begin = Next.Begin;
        Front.End = Middle;
        Pending.Add(Front);
        FPending Back;
        Back.Node = Child + 1;
        Back.Begin = Middle;
        Back.End = Next.End;
        Pending.Add(Back);
    }
}

int32 FMeshes::FitBvhNode(FMeshData& Data, const TArray<FVector>& Centers, int32 Node, int32 Begin, int32 End)
{
    FVector Min = FVector(FMath::MaxFloat, FMath::MaxFloat, FMath::MaxFloat);
    FVector Max = -Min;
    FVector CenterMin = Min;
    FVector CenterMax = Max;
    for (int32 Index = Begin; Index < End; ++Index)
    {
        const int32 Triangle = Data.BvhTriangles[Index];
        for (int32 Point = 0; Point < 3; ++Point)
        {
            const FVector Position = GetCorner(Data, Triangle, Point);
            Min = FVector::Min(Min, Position);
            Max = FVector::Max(Max, Position);
        }
        CenterMin = FVector::Min(CenterMin, Centers[Triangle]);
        CenterMax = FVector::Max(CenterMax, Centers[Triangle]);
    }
    Data.BvhNodes[Node].Min = Min;
    Data.BvhNodes[Node].Max = Max;
    const FVector Extent = CenterMax - CenterMin;
    return Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : (Extent.Y >= Extent.Z ? 1 : 2);
}

const FVector& FMeshes::GetCorner(const FMeshData& Data, int32 Triangle, int32 Corner)
{
    return Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3 + Corner])].Position;
}

void FMeshes::FinishParts(FMeshData& Data)
{
    for (int32 Index = 0; Index < Data.Parts.Num(); ++Index)
    {
        FVector Min = FVector(FMath::MaxFloat, FMath::MaxFloat, FMath::MaxFloat);
        FVector Max = -Min;
        for (const FVector& Point : GetFullMeshPoints(Data, Index))
        {
            Min = FVector::Min(Min, Point);
            Max = FVector::Max(Max, Point);
        }
        Data.Parts[Index].BoundsMin = Min.X <= Max.X ? Min : FVector::Zero();
        Data.Parts[Index].BoundsMax = Min.X <= Max.X ? Max : FVector::Zero();
    }
}

void FMeshes::EstimateLodErrors(FMeshData& Data)
{
    int32 LevelCount = 1;
    for (const FMeshSection& Section : Data.Sections)
    {
        LevelCount = FMath::Max(LevelCount, Section.Lod + 1);
    }
    if (Data.LodErrors.Num() == LevelCount)
    {
        return;
    }

    // The body and each part are measured on their own, as a part's levels lie in its own space; a level takes the
    // largest error of them, both ways, so a level whose corners lie on the full surface still counts the detail it
    // drops, and a piece missing from a level counts as off by its whole size
    Data.LodErrors.Clear();
    Data.LodErrors.SetNum(LevelCount);
    for (int32 Part = -1; Part < Data.Parts.Num() && LevelCount > 1; ++Part)
    {
        const FMeshData Full = CopyPiece(Data, 0, Part);
        if (Full.BvhNodes.IsEmpty())
        {
            continue;
        }
        const float Reach = FMath::Max((Full.BoundsMax - Full.BoundsMin).Length(), 1.0f);
        for (int32 Level = 1; Level < LevelCount; ++Level)
        {
            const FMeshData Simpler = CopyPiece(Data, Level, Part);
            const float Error = FMath::Max(MeasureCorners(Simpler, Full, Reach), MeasureCorners(Full, Simpler, Reach));
            Data.LodErrors[Level] = FMath::Max(Data.LodErrors[Level], Error);
        }
    }
}

FMeshData FMeshes::CopyPiece(const FMeshData& Data, int32 Level, int32 Part)
{
    FMeshData Piece;
    Piece.Vertices = Data.Vertices;
    Piece.Indices = Data.Indices;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod == Level && Section.Part == Part)
        {
            FMeshSection& Added = Piece.Sections[Piece.Sections.Add(Section)];
            Added.Lod = 0;
            Added.Part = -1;
        }
    }
    Finish(Piece);
    return Piece;
}

float FMeshes::MeasureCorners(const FMeshData& From, const FMeshData& Onto, float Reach)
{
    float Error = 0.0f;
    for (const FMeshSection& Section : From.Sections)
    {
        if (Section.Lod != 0 || Section.Part >= 0)
        {
            continue;
        }
        const int32 Stride = FMath::Max(static_cast<int32>(Section.IndexCount) / MostErrorSamples, 1);
        for (uint32 Index = Section.FirstIndex;
            Index < Section.FirstIndex + Section.IndexCount && Index < static_cast<uint32>(From.Indices.Num());
            Index += static_cast<uint32>(Stride))
        {
            const int32 Corner = static_cast<int32>(From.Indices[Index]);
            if (From.Vertices.IsValidIndex(Corner))
            {
                Error = FMath::Max(Error, GetSurfaceDistance(Onto, From.Vertices[Corner].Position, Reach));
            }
        }
    }
    return Error;
}

float FMeshes::GetSurfaceDistance(const FMeshData& Data, const FVector& Point, float MaxDistance)
{
    if (Data.BvhNodes.IsEmpty())
    {
        return MaxDistance;
    }
    float Best = MaxDistance * MaxDistance;
    int32 Pending[MostTreeDepth];
    int32 PendingCount = 0;
    Pending[PendingCount++] = 0;
    while (PendingCount > 0)
    {
        // A box farther than the nearest point found so far cannot hold a nearer one
        const FMeshBvhNode& Node = Data.BvhNodes[Pending[--PendingCount]];
        if (GetBoxDistanceSquared(Node, Point) > Best)
        {
            continue;
        }
        if (Node.Count == 0)
        {
            // The nearer child is opened first, so the nearest point found early rules out most other boxes
            const int32 Near = Node.FirstOrChild;
            const bool bSecondNearer = GetBoxDistanceSquared(Data.BvhNodes[Near + 1], Point)
                < GetBoxDistanceSquared(Data.BvhNodes[Near], Point);
            Pending[PendingCount++] = bSecondNearer ? Near : Near + 1;
            Pending[PendingCount++] = bSecondNearer ? Near + 1 : Near;
            continue;
        }
        for (int32 Index = Node.FirstOrChild; Index < Node.FirstOrChild + Node.Count; ++Index)
        {
            const int32 Triangle = Data.BvhTriangles[Index];
            const FVector Closest = GetClosestOnTriangle(
                Point, GetCorner(Data, Triangle, 0), GetCorner(Data, Triangle, 1), GetCorner(Data, Triangle, 2));
            Best = FMath::Min(Best, (Closest - Point).LengthSquared());
        }
    }
    return FMath::Sqrt(Best);
}

float FMeshes::GetBoxDistanceSquared(const FMeshBvhNode& Node, const FVector& Point)
{
    const FVector Outside = FVector(FMath::Max(FMath::Max(Node.Min.X - Point.X, Point.X - Node.Max.X), 0.0f),
        FMath::Max(FMath::Max(Node.Min.Y - Point.Y, Point.Y - Node.Max.Y), 0.0f),
        FMath::Max(FMath::Max(Node.Min.Z - Point.Z, Point.Z - Node.Max.Z), 0.0f));
    return Outside.LengthSquared();
}

FVector FMeshes::GetClosestOnTriangle(const FVector& Point, const FVector& A, const FVector& B, const FVector& C)
{
    // A triangle with almost no area is a line, whose nearest point lies on whichever of its edges is nearest: the
    // regions below cannot tell its sides apart
    const FVector AlongB = B - A;
    const FVector AlongC = C - A;
    if (FVector::CrossProduct(AlongB, AlongC).LengthSquared()
        <= FlatTriangle * AlongB.LengthSquared() * AlongC.LengthSquared())
    {
        const FVector OnAB = GetClosestOnSegment(Point, A, B);
        const FVector OnAC = GetClosestOnSegment(Point, A, C);
        const FVector OnBC = GetClosestOnSegment(Point, B, C);
        const float ToAB = (OnAB - Point).LengthSquared();
        const float ToAC = (OnAC - Point).LengthSquared();
        const float ToBC = (OnBC - Point).LengthSquared();
        return ToAB <= ToAC && ToAB <= ToBC ? OnAB : (ToAC <= ToBC ? OnAC : OnBC);
    }

    // Which of the triangle's corners, edges or face is nearest, from the point's place against each edge
    const FVector FromA = Point - A;
    const float DotBA = FVector::DotProduct(AlongB, FromA);
    const float DotCA = FVector::DotProduct(AlongC, FromA);
    if (DotBA <= 0.0f && DotCA <= 0.0f)
    {
        return A;
    }
    const FVector FromB = Point - B;
    const float DotBB = FVector::DotProduct(AlongB, FromB);
    const float DotCB = FVector::DotProduct(AlongC, FromB);
    if (DotBB >= 0.0f && DotCB <= DotBB)
    {
        return B;
    }
    const float EdgeC = DotBA * DotCB - DotBB * DotCA;
    if (EdgeC <= 0.0f && DotBA >= 0.0f && DotBB <= 0.0f)
    {
        return A + AlongB * (DotBA / (DotBA - DotBB));
    }
    const FVector FromC = Point - C;
    const float DotBC = FVector::DotProduct(AlongB, FromC);
    const float DotCC = FVector::DotProduct(AlongC, FromC);
    if (DotCC >= 0.0f && DotBC <= DotCC)
    {
        return C;
    }
    const float EdgeB = DotBC * DotCA - DotBA * DotCC;
    if (EdgeB <= 0.0f && DotCA >= 0.0f && DotCC <= 0.0f)
    {
        return A + AlongC * (DotCA / (DotCA - DotCC));
    }
    const float EdgeA = DotBB * DotCC - DotBC * DotCB;
    if (EdgeA <= 0.0f && DotCB - DotBB >= 0.0f && DotBC - DotCC >= 0.0f)
    {
        return B + (C - B) * ((DotCB - DotBB) / ((DotCB - DotBB) + (DotBC - DotCC)));
    }
    const float Sum = EdgeA + EdgeB + EdgeC;
    return A + AlongB * (EdgeB / Sum) + AlongC * (EdgeC / Sum);
}

FVector FMeshes::GetClosestOnSegment(const FVector& Point, const FVector& A, const FVector& B)
{
    const FVector Along = B - A;
    const float LengthSquared = Along.LengthSquared();
    if (LengthSquared <= 0.0f)
    {
        return A;
    }
    return A + Along * FMath::Clamp(FVector::DotProduct(Point - A, Along) / LengthSquared, 0.0f, 1.0f);
}

TOptional<float> FMeshes::Raycast(
    const FMeshData& Data, const FVector& Start, const FVector& Direction, float MaxDistance)
{
    if (Data.BvhNodes.IsEmpty())
    {
        return {};
    }
    const FVector InverseDirection = GetInverse(Direction);
    float Best = MaxDistance;
    bool bHit = false;
    int32 Pending[MostTreeDepth];
    int32 PendingCount = 0;
    Pending[PendingCount++] = 0;
    while (PendingCount > 0)
    {
        const FMeshBvhNode& Node = Data.BvhNodes[Pending[--PendingCount]];
        if (!IntersectBox(Start, InverseDirection, Node.Min, Node.Max, Best).IsSet())
        {
            continue;
        }
        if (Node.Count == 0)
        {
            Pending[PendingCount++] = Node.FirstOrChild;
            Pending[PendingCount++] = Node.FirstOrChild + 1;
            continue;
        }
        for (int32 Index = Node.FirstOrChild; Index < Node.FirstOrChild + Node.Count; ++Index)
        {
            const int32 Triangle = Data.BvhTriangles[Index];
            const FVector& A = GetCorner(Data, Triangle, 0);
            const FVector& B = GetCorner(Data, Triangle, 1);
            const FVector& C = GetCorner(Data, Triangle, 2);
            if (const TOptional<float> Distance = IntersectTriangle(Start, Direction, A, B, C);
                Distance.IsSet() && Distance.GetValue() < Best)
            {
                Best = Distance.GetValue();
                bHit = true;
            }
        }
    }
    if (!bHit)
    {
        return {};
    }
    return Best;
}

int32 FMeshes::FindNode(const FMeshData& Data, FStringView Name)
{
    return Data.Nodes.IndexOfByPredicate([Name](const FMeshNode& Node)
    {
        return Node.Name == Name;
    });
}

int32 FMeshes::FindPart(const FMeshData& Data, FStringView Name)
{
    const FStringView Base = GetBaseName(Name);
    return Data.Parts.IndexOfByPredicate([&Data, Base](const FMeshPart& Part)
    {
        return Data.Nodes.IsValidIndex(Part.Node)
            && GetBaseName(Data.Nodes[Part.Node].Name).Equals(Base, ECaseSensitivity::Insensitive);
    });
}

FStringView FMeshes::GetPartDisplayName(FStringView Name)
{
    return Name.StartsWith(PartPrefix, ECaseSensitivity::Insensitive) ? Name.Mid(PartPrefix.Len()) : Name;
}

TArray<FString> FMeshes::GetPartNames(const FMeshData& Data)
{
    TArray<FString> Names;
    for (const FMeshPart& Part : Data.Parts)
    {
        Names.Add(Data.Nodes.IsValidIndex(Part.Node) ? FString(GetBaseName(Data.Nodes[Part.Node].Name)) : FString());
    }
    return Names;
}

uint64 FMeshes::GetPartKey(FStringView Name)
{
    // FNV-1a over the name in lower case, so no string is made for entities that move every frame
    static constexpr uint64 Offset = 14695981039346656037ull;
    static constexpr uint64 Prime = 1099511628211ull;
    const FStringView Base = GetBaseName(Name);
    uint64 Key = Offset;
    for (int32 Index = 0; Index < Base.Len(); ++Index)
    {
        const char Character = Base[Index];
        Key = (Key ^ static_cast<uint8>(Character >= 'A' && Character <= 'Z' ? Character - 'A' + 'a' : Character))
            * Prime;
    }
    return Key != 0 ? Key : 1;
}

int32 FMeshes::GetLod(FStringView Name)
{
    // _LOD1 to _LOD7: five characters at the end
    static constexpr int32 EndingLength = 5;
    const char Digit = Name.Len() >= EndingLength ? Name[Name.Len() - 1] : '\0';
    if (Digit >= '1' && Digit <= '0' + MostSimplerLods
        && Name.Mid(Name.Len() - EndingLength, 4).Equals("_LOD", ECaseSensitivity::Insensitive))
    {
        return Digit - '0';
    }
    return 0;
}

FStringView FMeshes::GetBaseName(FStringView Name)
{
    // A level of detail's ending is five characters
    return GetLod(Name) > 0 ? Name.LeftChop(5) : Name;
}

FTransform FMeshes::GetNodeTransform(const FMeshData& Data, int32 Node)
{
    FTransform Result;
    for (int32 Current = Node; Data.Nodes.IsValidIndex(Current); Current = Data.Nodes[Current].Parent)
    {
        Result = Result * Data.Nodes[Current].Transform;
    }
    return Result;
}

TArray<FVector> FMeshes::GetFullMeshPoints(const FMeshData& Data, int32 Part)
{
    TArray<uint8> Used;
    Used.SetNum(Data.Vertices.Num());
    for (const int32 Triangle : GetFullTriangles(Data, Part))
    {
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            Used[static_cast<int32>(Data.Indices[Triangle * 3 + Corner])] = 1;
        }
    }
    TArray<FVector> Points;
    for (int32 Index = 0; Index < Data.Vertices.Num(); ++Index)
    {
        if (Used[Index] != 0)
        {
            Points.Add(Data.Vertices[Index].Position);
        }
    }
    return Points;
}

TArray<int32> FMeshes::GetFullTriangles(const FMeshData& Data, int32 Part)
{
    // A corner out of range leaves its triangle out
    const auto IsValid = [&Data](int32 Triangle)
    {
        for (int32 Corner = 0; Corner < 3; ++Corner)
        {
            if (static_cast<int32>(Data.Indices[Triangle * 3 + Corner]) >= Data.Vertices.Num())
            {
                return false;
            }
        }
        return true;
    };
    TArray<int32> Triangles;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (Section.Lod != 0 || Section.Part != Part)
        {
            continue;
        }
        const int32 Last =
            FMath::Min(static_cast<int32>((Section.FirstIndex + Section.IndexCount) / 3), Data.Indices.Num() / 3);
        for (int32 Triangle = static_cast<int32>(Section.FirstIndex / 3); Triangle < Last; ++Triangle)
        {
            if (IsValid(Triangle))
            {
                Triangles.Add(Triangle);
            }
        }
    }
    return Triangles;
}

bool FMeshes::HasTriangles(const FMeshData& Data, const FMeshSection& Section)
{
    return Section.IndexCount > 0 && Section.FirstIndex + Section.IndexCount <= static_cast<uint32>(Data.Indices.Num());
}

TArray<int32> FMeshes::GetDrawnLevels(const FMeshData& Data)
{
    TArray<int32> Levels;
    for (const FMeshSection& Section : Data.Sections)
    {
        if (HasTriangles(Data, Section))
        {
            Levels.AddUnique(FMath::Max(Section.Lod, 0));
        }
    }
    Levels.Sort();
    return Levels;
}

TOptional<float> FMeshes::IntersectTriangle(
    const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, const FVector& C)
{
    // The point in the triangle's own coordinates, U along AB and V along AC
    const FVector First = B - A;
    const FVector Second = C - A;
    const FVector Across = FVector::CrossProduct(Direction, Second);
    const float Determinant = FVector::DotProduct(First, Across);
    if (FMath::Abs(Determinant) < 1.0e-12f)
    {
        return {};
    }
    const float InverseDeterminant = 1.0f / Determinant;
    const FVector FromA = Start - A;
    const float U = FVector::DotProduct(FromA, Across) * InverseDeterminant;
    if (U < 0.0f || U > 1.0f)
    {
        return {};
    }
    const FVector Up = FVector::CrossProduct(FromA, First);
    const float V = FVector::DotProduct(Direction, Up) * InverseDeterminant;
    if (V < 0.0f || U + V > 1.0f)
    {
        return {};
    }
    const float Distance = FVector::DotProduct(Second, Up) * InverseDeterminant;
    if (Distance <= 0.0f)
    {
        return {};
    }
    return Distance;
}

TOptional<float> FMeshes::IntersectBox(
    const FVector& Start, const FVector& InverseDirection, const FVector& Min, const FVector& Max, float MaxDistance)
{
    float Enter = 0.0f;
    float Leave = MaxDistance;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        float Near = (Min[Axis] - Start[Axis]) * InverseDirection[Axis];
        float Far = (Max[Axis] - Start[Axis]) * InverseDirection[Axis];
        if (Near > Far)
        {
            Swap(Near, Far);
        }
        Enter = FMath::Max(Enter, Near);
        Leave = FMath::Min(Leave, Far);
        if (Enter > Leave)
        {
            return {};
        }
    }
    return Enter;
}

FVector FMeshes::GetInverse(const FVector& Direction)
{
    const auto Inverse = [](float Value)
    {
        return Value != 0.0f ? 1.0f / Value : (Value >= 0.0f ? FMath::MaxFloat : -FMath::MaxFloat);
    };
    return FVector(Inverse(Direction.X), Inverse(Direction.Y), Inverse(Direction.Z));
}
