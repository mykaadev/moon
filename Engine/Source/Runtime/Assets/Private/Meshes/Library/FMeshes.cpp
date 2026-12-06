#include "Meshes/Library/FMeshes.h"

#include "Profiling/MTraceScope.h"

#include <algorithm>
#include <cfloat>

// The most triangles a leaf of the tree of boxes holds
static constexpr int32 MostLeafTriangles = 4;

// Room for the boxes a raycast still has to visit: halving at each level keeps the tree below 32 levels, and the walk holds at most one box more than the depth
static constexpr int32 MostTreeDepth = 64;

void FMeshes::Finish(FMeshData& Data)
{
    ENGINE_TRACE_SCOPE("Meshes.Finish");
    const TArray<int32> Triangles = GetFullTriangles(Data);
    Data.BvhNodes.Clear();
    Data.BvhTriangles = Triangles;
    if (Triangles.IsEmpty())
    {
        Data.BoundsMin = FVector::Zero();
        Data.BoundsMax = FVector::Zero();
        return;
    }

    // The box and the middle of each triangle
    const auto Corner = [&Data](int32 Triangle, int32 Index)
    {
        return Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3 + Index])].Position;
    };
    TArray<FVector> Centers;
    Centers.SetNum(Data.Indices.Num() / 3);
    for (const int32 Triangle : Triangles)
    {
        Centers[Triangle] = (Corner(Triangle, 0) + Corner(Triangle, 1) + Corner(Triangle, 2)) / 3.0f;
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
    Pending.Add({.Node = 0, .Begin = 0, .End = Triangles.Num()});
    while (!Pending.IsEmpty())
    {
        const FPending Next = Pending.Pop();
        FVector Min{FLT_MAX, FLT_MAX, FLT_MAX};
        FVector Max{-FLT_MAX, -FLT_MAX, -FLT_MAX};
        FVector CenterMin = Min;
        FVector CenterMax = Max;
        for (int32 Index = Next.Begin; Index < Next.End; ++Index)
        {
            const int32 Triangle = Data.BvhTriangles[Index];
            for (int32 Point = 0; Point < 3; ++Point)
            {
                const FVector Position = Corner(Triangle, Point);
                Min = FVector::Min(Min, Position);
                Max = FVector::Max(Max, Position);
            }
            const FVector& Center = Centers[Triangle];
            CenterMin = FVector::Min(CenterMin, Center);
            CenterMax = FVector::Max(CenterMax, Center);
        }
        Data.BvhNodes[Next.Node].Min = Min;
        Data.BvhNodes[Next.Node].Max = Max;
        const int32 Count = Next.End - Next.Begin;
        if (Count <= MostLeafTriangles)
        {
            Data.BvhNodes[Next.Node].FirstOrChild = Next.Begin;
            Data.BvhNodes[Next.Node].Count = Count;
            continue;
        }
        const FVector Extent = CenterMax - CenterMin;
        const int32 Axis = Extent.X >= Extent.Y && Extent.X >= Extent.Z ? 0 : (Extent.Y >= Extent.Z ? 1 : 2);
        const int32 Middle = Next.Begin + Count / 2;
        int32* const First = Data.BvhTriangles.GetData();
        std::nth_element(First + Next.Begin, First + Middle, First + Next.End, [&Centers, Axis](int32 Left, int32 Right)
        {
            return Centers[Left][Axis] < Centers[Right][Axis];
        });
        const int32 Child = Data.BvhNodes.Num();
        Data.BvhNodes.Add(FMeshBvhNode());
        Data.BvhNodes.Add(FMeshBvhNode());
        Data.BvhNodes[Next.Node].FirstOrChild = Child;
        Data.BvhNodes[Next.Node].Count = 0;
        Pending.Add({.Node = Child, .Begin = Next.Begin, .End = Middle});
        Pending.Add({.Node = Child + 1, .Begin = Middle, .End = Next.End});
    }
    Data.BoundsMin = Data.BvhNodes[0].Min;
    Data.BoundsMax = Data.BvhNodes[0].Max;
}

TOptional<float> FMeshes::Raycast(const FMeshData& Data, const FVector& Start, const FVector& Direction, float MaxDistance)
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
            const FVector& A = Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3])].Position;
            const FVector& B = Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3 + 1])].Position;
            const FVector& C = Data.Vertices[static_cast<int32>(Data.Indices[Triangle * 3 + 2])].Position;
            if (const TOptional<float> Distance = IntersectTriangle(Start, Direction, A, B, C); Distance.IsSet() && Distance.GetValue() < Best)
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
    return Data.Parts.IndexOfByPredicate([&Data, Base](int32 Node)
    {
        return Data.Nodes.IsValidIndex(Node) && GetBaseName(Data.Nodes[Node].Name).Equals(Base, ECaseSensitivity::Insensitive);
    });
}

TArray<FString> FMeshes::GetPartNames(const FMeshData& Data)
{
    TArray<FString> Names;
    for (const int32 Node : Data.Parts)
    {
        Names.Add(Data.Nodes.IsValidIndex(Node) ? FString(GetBaseName(Data.Nodes[Node].Name)) : FString());
    }
    return Names;
}

uint64 FMeshes::GetPartKey(FStringView Name)
{
    const uint64 Key = FString(GetBaseName(Name)).ToLower().GetTypeHash();
    return Key != 0 ? Key : 1;
}

FStringView FMeshes::GetBaseName(FStringView Name)
{
    // _LOD1 to _LOD7: a level of detail's ending is five characters
    static constexpr int32 EndingLength = 5;
    const char Digit = Name.Len() > EndingLength ? Name[Name.Len() - 1] : '\0';
    if (Digit >= '1' && Digit <= '7' && Name.Mid(Name.Len() - EndingLength, 4).Equals("_LOD", ECaseSensitivity::Insensitive))
    {
        return Name.LeftChop(EndingLength);
    }
    return Name;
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

TArray<FVector> FMeshes::GetFullMeshPoints(const FMeshData& Data)
{
    TArray<uint8> Used;
    Used.SetNum(Data.Vertices.Num());
    for (const int32 Triangle : GetFullTriangles(Data))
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

TArray<int32> FMeshes::GetFullTriangles(const FMeshData& Data)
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
        if (Section.Lod != 0)
        {
            continue;
        }
        const int32 Last = FMath::Min(static_cast<int32>((Section.FirstIndex + Section.IndexCount) / 3), Data.Indices.Num() / 3);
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

TOptional<float> FMeshes::IntersectTriangle(const FVector& Start, const FVector& Direction, const FVector& A, const FVector& B, const FVector& C)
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

TOptional<float> FMeshes::IntersectBox(const FVector& Start, const FVector& InverseDirection, const FVector& Min, const FVector& Max, float MaxDistance)
{
    float Enter = 0.0f;
    float Leave = MaxDistance;
    for (int32 Axis = 0; Axis < 3; ++Axis)
    {
        float Near = (Min[Axis] - Start[Axis]) * InverseDirection[Axis];
        float Far = (Max[Axis] - Start[Axis]) * InverseDirection[Axis];
        if (Near > Far)
        {
            std::swap(Near, Far);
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
        return Value != 0.0f ? 1.0f / Value : (Value >= 0.0f ? FLT_MAX : -FLT_MAX);
    };
    return {Inverse(Direction.X), Inverse(Direction.Y), Inverse(Direction.Z)};
}
