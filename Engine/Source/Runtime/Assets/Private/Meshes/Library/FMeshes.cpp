#include "Meshes/Library/FMeshes.h"

#include "Profiling/MTraceScope.h"

#include <algorithm>
#include <cfloat>

// The most triangles a leaf of the tree of boxes holds
static constexpr int32 MostLeafTriangles = 4;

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
                Min = {FMath::Min(Min.X, Position.X), FMath::Min(Min.Y, Position.Y), FMath::Min(Min.Z, Position.Z)};
                Max = {FMath::Max(Max.X, Position.X), FMath::Max(Max.Y, Position.Y), FMath::Max(Max.Z, Position.Z)};
            }
            const FVector& Center = Centers[Triangle];
            CenterMin = {FMath::Min(CenterMin.X, Center.X), FMath::Min(CenterMin.Y, Center.Y), FMath::Min(CenterMin.Z, Center.Z)};
            CenterMax = {FMath::Max(CenterMax.X, Center.X), FMath::Max(CenterMax.Y, Center.Y), FMath::Max(CenterMax.Z, Center.Z)};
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
            return GetAxis(Centers[Left], Axis) < GetAxis(Centers[Right], Axis);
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
    const auto Inverse = [](float Value)
    {
        return Value != 0.0f ? 1.0f / Value : (Value >= 0.0f ? FLT_MAX : -FLT_MAX);
    };
    const FVector InverseDirection{Inverse(Direction.X), Inverse(Direction.Y), Inverse(Direction.Z)};
    float Best = MaxDistance;
    bool bHit = false;
    TArray<int32> Pending;
    Pending.Add(0);
    while (!Pending.IsEmpty())
    {
        const FMeshBvhNode& Node = Data.BvhNodes[Pending.Pop()];
        if (!IntersectBox(Start, InverseDirection, Node.Min, Node.Max, Best).IsSet())
        {
            continue;
        }
        if (Node.Count == 0)
        {
            Pending.Add(Node.FirstOrChild);
            Pending.Add(Node.FirstOrChild + 1);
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
        const float Origin = GetAxis(Start, Axis);
        const float Inverse = GetAxis(InverseDirection, Axis);
        float Near = (GetAxis(Min, Axis) - Origin) * Inverse;
        float Far = (GetAxis(Max, Axis) - Origin) * Inverse;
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

float FMeshes::GetAxis(const FVector& Vector, int32 Axis)
{
    return Axis == 0 ? Vector.X : (Axis == 1 ? Vector.Y : Vector.Z);
}
