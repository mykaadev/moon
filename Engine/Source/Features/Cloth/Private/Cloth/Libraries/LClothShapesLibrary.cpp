#include "Cloth/Libraries/LClothShapesLibrary.h"

#include "Assets/Meshes/Types/FMeshData.h"
#include "Assets/Meshes/Types/FMeshPose.h"
#include "Core/Math/Types/FTransform.h"
#include "World/Sprites/Types/FSpritePose.h"
#include "World/Types/FScenePlane.h"

// How close to an edge of the mesh a point counts as on it, as a share of the size of the mesh
static constexpr float EdgeShare = 0.01f;

// A place, to find corners that share it
struct FPlaceKey final
{
    /** Constructor */
    explicit FPlaceKey(const FVector& InPlace)
        : Place(InPlace)
    {
    }

    /** The place */
    FVector Place;

    /** True when both are the same place */
    [[nodiscard]] bool operator==(const FPlaceKey& Other) const = default;

    /** The key's hash, for maps */
    [[nodiscard]] uint64 GetTypeHash() const
    {
        // Adding zero makes one of the two zeros that floats have
        return HashCombine(HashCombine(LMathLibrary::BitCast<uint32>(Place.X + 0.0f), LMathLibrary::BitCast<uint32>(Place.Y + 0.0f)), LMathLibrary::BitCast<uint32>(Place.Z + 0.0f));
    }
};

TResult<FClothShape> LClothShapesLibrary::Make(const FMeshData& Data, const FVector& Scale, EClothHold HeldAt)
{
    FClothShape Shape;
    AddPoints(Shape, Data, Scale);
    if (Shape.Rest.Num() > MostPoints)
    {
        return MakeError("its mesh has {} points, and a cloth has {} at the most. Use a mesh with fewer triangles.", Shape.Rest.Num(), MostPoints);
    }
    TArray<FThread> Edges;
    TArray<FThread> Folds;
    AddTriangles(Shape, Data, Edges, Folds);
    if (Shape.Triangles.IsEmpty())
    {
        return MakeError("its mesh has no triangles.");
    }

    // The points of parts that move on their own stay where they are
    for (int32 Index = 0; Index < Shape.Rest.Num(); ++Index)
    {
        Shape.Free[Index] = Shape.Shares[Index] > 0.0f ? 1.0f : 0.0f;
    }
    Hold(Shape, Data, HeldAt);
    AddAnchors(Shape, Edges, Folds);
    Shape.Edges = MakeFours(Shape, Edges);
    Shape.Folds = MakeFours(Shape, Folds);
    AddCorners(Shape, Data, Scale);
    return Shape;
}

void LClothShapesLibrary::AddPoints(FClothShape& Shape, const FMeshData& Data, const FVector& Scale)
{
    // Corners meet at one point although their normals or their places on the texture differ
    TMap<FPlaceKey, int32> Found;
    Shape.Corners.SetNum(Data.Vertices.Num());
    for (int32 Index = 0; Index < Data.Vertices.Num(); ++Index)
    {
        const FVector& Place = Data.Vertices[Index].Position;
        const int32* const Same = Found.Find(FPlaceKey(Place));
        Shape.Corners[Index].Point = Same != nullptr ? *Same : Shape.Rest.Num();
        if (Same == nullptr)
        {
            Found.Add(FPlaceKey(Place), Shape.Rest.Num());
            Shape.Rest.Add(Place * Scale);
        }
    }
    Shape.Free.SetNum(Shape.Rest.Num());
    Shape.Shares.SetNum(Shape.Rest.Num());
    Shape.Beside.SetNum(Shape.Rest.Num());
    for (int32 Index = 0; Index < Shape.Rest.Num(); ++Index)
    {
        Shape.Free[Index] = 1.0f;
        Shape.Shares[Index] = 0.0f;
        Shape.Beside[Index] = Index;
    }
}

void LClothShapesLibrary::AddTriangles(FClothShape& Shape, const FMeshData& Data, TArray<FThread>& OutEdges, TArray<FThread>& OutFolds)
{
    // By the two points of an edge, the lower first: the point across it in the first triangle that has it
    TMap<uint64, int32> Across;
    const auto AddThread = [&Shape](TArray<FThread>& Threads, int32 A, int32 B)
    {
        FThread& Thread = Threads.Emplace();
        Thread.A = A;
        Thread.B = B;
        Thread.Length = (Shape.Rest[A] - Shape.Rest[B]).Length();
    };
    for (const FMeshSection& Section : Data.Sections)
    {
        for (uint32 First = Section.FirstIndex; Section.Part == -1 && First + 2 < Section.FirstIndex + Section.IndexCount; First += 3)
        {
            int32 Points[3] = {};
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                Points[Corner] = Shape.Corners[static_cast<int32>(Data.Indices[static_cast<int32>(First) + Corner])].Point;
            }
            if (Points[0] == Points[1] || Points[1] == Points[2] || Points[2] == Points[0])
            {
                continue;
            }
            for (int32 Corner = 0; Corner < 3; ++Corner)
            {
                const int32 A = Points[Corner];
                const int32 B = Points[(Corner + 1) % 3];
                const int32 Other = Points[(Corner + 2) % 3];
                Shape.Triangles.Add(A);
                Shape.Shares[A] += 1.0f;
                Shape.Beside[A] = Shape.Beside[A] == A ? B : Shape.Beside[A];
                const uint64 Key = (static_cast<uint64>(LMathLibrary::Min(A, B)) << 32) | static_cast<uint64>(LMathLibrary::Max(A, B));
                if (const int32* const Known = Across.Find(Key); Known == nullptr)
                {
                    Across.Add(Key, Other);
                    AddThread(OutEdges, A, B);
                }
                else if (*Known != Other)
                {
                    AddThread(OutFolds, *Known, Other);
                }
            }
        }
    }
    const int32 Spare = Shape.Rest.Num();
    for (int32 First = 0; First < Shape.Triangles.Num(); First += 12)
    {
        FClothShape::FTriangles& Four = Shape.Fours.Emplace();
        for (int32 Lane = 0; Lane < 4; ++Lane)
        {
            const int32 Place = First + Lane * 3;
            const bool bThere = Place < Shape.Triangles.Num();
            Four.A[Lane] = bThere ? Shape.Triangles[Place] : Spare;
            Four.B[Lane] = bThere ? Shape.Triangles[Place + 1] : Spare;
            Four.C[Lane] = bThere ? Shape.Triangles[Place + 2] : Spare;
        }
    }
}

void LClothShapesLibrary::Hold(FClothShape& Shape, const FMeshData& Data, EClothHold HeldAt)
{
    if (HeldAt == EClothHold::Nothing)
    {
        return;
    }
    if (HeldAt == EClothHold::Model)
    {
        for (const FMeshSection& Section : Data.Sections)
        {
            const bool bHeld = Section.Part == -1 && Data.Materials.IsValidIndex(Section.Material) && Data.Materials[Section.Material].bClothHeld;
            for (uint32 Index = Section.FirstIndex; bHeld && Index < Section.FirstIndex + Section.IndexCount; ++Index)
            {
                Shape.Free[Shape.Corners[static_cast<int32>(Data.Indices[static_cast<int32>(Index)])].Point] = 0.0f;
            }
        }
        return;
    }
    FVector Min = Shape.Rest[Shape.Triangles[0]];
    FVector Max = Min;
    for (const int32 Point : Shape.Triangles)
    {
        Min = FVector::Min(Min, Shape.Rest[Point]);
        Max = FVector::Max(Max, Shape.Rest[Point]);
    }
    const float Near = LMathLibrary::Max((Max - Min).Length() * EdgeShare, 0.01f);
    const bool bTop = HeldAt == EClothHold::TopEdge || HeldAt == EClothHold::TopCorners;
    const auto IsOnEdge = [&Max, Near, bTop](const FVector& Point) { return bTop ? Point.Z >= Max.Z - Near : Point.Y >= Max.Y - Near; };
    if (HeldAt == EClothHold::TopEdge || HeldAt == EClothHold::SideEdge)
    {
        for (int32 Index = 0; Index < Shape.Rest.Num(); ++Index)
        {
            Shape.Free[Index] = Shape.Free[Index] != 0.0f && !IsOnEdge(Shape.Rest[Index]) ? 1.0f : 0.0f;
        }
        return;
    }

    // The two ends of the edge, along the wider side of a top edge
    const int32 Along = bTop ? (Max.Y - Min.Y >= Max.X - Min.X ? 1 : 0) : 2;
    int32 First = IndexNone;
    int32 Last = IndexNone;
    for (int32 Index = 0; Index < Shape.Rest.Num(); ++Index)
    {
        if (Shape.Shares[Index] > 0.0f && IsOnEdge(Shape.Rest[Index]))
        {
            First = First == IndexNone || Shape.Rest[Index][Along] < Shape.Rest[First][Along] ? Index : First;
            Last = Last == IndexNone || Shape.Rest[Index][Along] > Shape.Rest[Last][Along] ? Index : Last;
        }
    }
    Shape.Free[First] = 0.0f;
    Shape.Free[Last] = 0.0f;
}

void LClothShapesLibrary::AddAnchors(FClothShape& Shape, TArray<FThread>& Edges, TArray<FThread>& Folds)
{
    // Rounds over all edges until no way gets shorter, forward and backward so few are needed
    static constexpr float Far = 1.0e9f;
    const int32 Count = Shape.Rest.Num();
    Shape.Anchors.SetNum(Count);
    Shape.AnchorLengths.SetNum(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const bool bHeld = Shape.Free[Index] == 0.0f;
        Shape.Anchors[Index] = bHeld ? Index : IndexNone;
        Shape.AnchorLengths[Index] = bHeld ? 0.0f : Far;
    }
    const auto Shorten = [&Shape](int32 From, int32 To, float Length)
    {
        if (Shape.AnchorLengths[From] + Length >= Shape.AnchorLengths[To])
        {
            return false;
        }
        Shape.AnchorLengths[To] = Shape.AnchorLengths[From] + Length;
        Shape.Anchors[To] = Shape.Anchors[From];
        return true;
    };
    bool bShorter = true;
    for (int32 Round = 0; bShorter && Round < Count; ++Round)
    {
        bShorter = false;
        for (int32 Index = 0; Index < Edges.Num(); ++Index)
        {
            const FThread& Edge = Edges[Round % 2 == 0 ? Index : Edges.Num() - 1 - Index];
            bShorter = Shorten(Edge.A, Edge.B, Edge.Length) || bShorter;
            bShorter = Shorten(Edge.B, Edge.A, Edge.Length) || bShorter;
        }
    }

    // A pull runs from what is held to the far end in one go when the threads are solved in that order
    const auto IsCloser = [&Shape](const FThread& A, const FThread& B)
    {
        return Shape.AnchorLengths[A.A] + Shape.AnchorLengths[A.B] < Shape.AnchorLengths[B.A] + Shape.AnchorLengths[B.B];
    };
    Edges.StableSort(IsCloser);
    Folds.StableSort(IsCloser);
}

TArray<FClothShape::FThreads> LClothShapesLibrary::MakeFours(const FClothShape& Shape, const TArray<FThread>& Threads)
{
    // The processor starts on the next fours before one is done, so a point comes again only this many fours later
    static constexpr int32 Apart = 3;

    // How many of the threads that are left may be taken before the first one
    static constexpr int32 Ahead = 24;

    // By point, the first four that may have it; and by thread, whether a four has it
    TArray<int32> Next;
    TArray<uint8> Taken;
    Next.SetNum(Shape.Rest.Num());
    Taken.SetNum(Threads.Num());
    for (int32& Four : Next)
    {
        Four = 0;
    }
    for (int32 Index = 0; Index < Threads.Num(); ++Index)
    {
        // Nothing moves between two points that are both held
        Taken[Index] = Shape.Free[Threads[Index].A] + Shape.Free[Threads[Index].B] == 0.0f ? 1 : 0;
    }
    TArray<FClothShape::FThreads> Fours;
    for (int32 First = 0; First < Threads.Num();)
    {
        if (Taken[First] != 0)
        {
            ++First;
            continue;
        }
        const int32 Four = Fours.Num();
        FClothShape::FThreads& Made = Fours.Emplace();
        for (int32 Lane = 0, Index = First; Lane < 4; ++Lane)
        {
            while (Index < LMathLibrary::Min(First + Ahead, Threads.Num())
                && (Taken[Index] != 0 || Next[Threads[Index].A] > Four || Next[Threads[Index].B] > Four))
            {
                ++Index;
            }
            if (Index == LMathLibrary::Min(First + Ahead, Threads.Num()))
            {
                Made.A[Lane] = Shape.Rest.Num();
                Made.B[Lane] = Shape.Rest.Num();
                continue;
            }
            const FThread& Thread = Threads[Index];
            const float Both = Shape.Free[Thread.A] + Shape.Free[Thread.B];
            Made.A[Lane] = Thread.A;
            Made.B[Lane] = Thread.B;
            Made.Length[Lane] = Thread.Length;
            Made.ShareA[Lane] = Shape.Free[Thread.A] / Both;
            Made.ShareB[Lane] = Shape.Free[Thread.B] / Both;
            Next[Thread.A] = Four + Apart;
            Next[Thread.B] = Four + Apart;
            Taken[Index] = 1;
        }
    }
    return Fours;
}

void LClothShapesLibrary::AddCorners(FClothShape& Shape, const FMeshData& Data, const FVector& Scale)
{
    // A normal turns the other way round under an uneven scale
    const FVector Turned(Scale.Y * Scale.Z, Scale.Z * Scale.X, Scale.X * Scale.Y);
    const TArray<FVector> Normals = GetNormals(Shape, Shape.Rest);
    for (int32 Index = 0; Index < Data.Vertices.Num(); ++Index)
    {
        FClothShape::FCorner& Corner = Shape.Corners[Index];
        const FVector& Up = Normals[Corner.Point];
        FVector Along;
        FVector Aside;
        GetAxes(Shape, Shape.Rest, Corner.Point, Up, Along, Aside);
        const FVector Normal = (Data.Vertices[Index].Normal * Turned).GetSafeNormal();
        const FVector Tangent = Data.Tangents.IsValidIndex(Index) ? (Data.Tangents[Index].Direction * Scale).GetSafeNormal() : FVector::Zero();
        Corner.Normal = FVector(FVector::DotProduct(Normal, Up), FVector::DotProduct(Normal, Along), FVector::DotProduct(Normal, Aside));
        Corner.Tangent = FVector(FVector::DotProduct(Tangent, Up), FVector::DotProduct(Tangent, Along), FVector::DotProduct(Tangent, Aside));
    }
}

FMeshData LClothShapesLibrary::MakeSheet(FVector2 Size, int32& OutColumns)
{
    // Square cells, this many along the longer side
    static constexpr float MostCells = 20.0f;
    const FVector2 Whole = FVector2(LMathLibrary::Max(LMathLibrary::Abs(Size.X), 0.1f), LMathLibrary::Max(LMathLibrary::Abs(Size.Y), 0.1f));
    const float Cell = LMathLibrary::Max(Whole.X, Whole.Y) / MostCells;
    const int32 Across = LMathLibrary::Max(static_cast<int32>(LMathLibrary::Round(Whole.X / Cell)), 1);
    const int32 Down = LMathLibrary::Max(static_cast<int32>(LMathLibrary::Round(Whole.Y / Cell)), 1);
    OutColumns = Across + 1;
    FMeshData Data;
    for (int32 Row = 0; Row <= Down; ++Row)
    {
        for (int32 Column = 0; Column <= Across; ++Column)
        {
            FMeshVertex& Vertex = Data.Vertices.Emplace();
            Vertex.Position = FVector(0.0f, (0.5f - static_cast<float>(Column) / static_cast<float>(Across)) * Whole.X,
                (0.5f - static_cast<float>(Row) / static_cast<float>(Down)) * Whole.Y);
            Vertex.Normal = FVector::Forward();
        }
    }
    for (int32 Square = 0; Square < Across * Down; ++Square)
    {
        // Every other square is cut the other way, so it folds alike to both sides
        const int32 Column = Square % Across;
        const int32 Row = Square / Across;
        const uint32 A = static_cast<uint32>(Row * OutColumns + Column);
        const uint32 B = A + 1;
        const uint32 C = A + static_cast<uint32>(OutColumns);
        const uint32 D = C + 1;
        const bool bOther = ((Column + Row) & 1) != 0;
        for (const uint32 Index : {A, C, bOther ? D : B, bOther ? A : B, bOther ? D : C, bOther ? B : D})
        {
            Data.Indices.Add(Index);
        }
    }
    FMeshSection& Section = Data.Sections.Emplace();
    Section.IndexCount = static_cast<uint32>(Data.Indices.Num());
    Data.Materials.Add(FMeshMaterial());
    return Data;
}

void LClothShapesLibrary::PlaceSheet(FClothShape& Shape, int32 Columns, FVector2 Size, FVector2 Middle, const FScenePlane& Plane)
{
    // Pictures count down where the plane counts up, and an entity that faces no angle need not look along the plane's X
    const FQuat Back = Plane.FromPlaneAngle(0.0f).Inverse();
    const int32 Rows = Shape.Corners.Num() / Columns;
    for (int32 Corner = 0; Corner < Shape.Corners.Num(); ++Corner)
    {
        const float Right = static_cast<float>(Corner % Columns) / static_cast<float>(Columns - 1) - 0.5f;
        const float Down = static_cast<float>(Corner / Columns) / static_cast<float>(Rows - 1) - 0.5f;
        Shape.Rest[Shape.Corners[Corner].Point] = Back.RotateVector(Plane.FromPlane(FVector2(Middle.X + Right * Size.X, -Middle.Y - Down * Size.Y)));
    }
}

TSharedPtr<FSpritePose> LClothShapesLibrary::MakePose(const FClothShape& Shape, TArrayView<const FVector> Points, int32 Columns, const FScenePlane& Plane)
{
    // Seen a little from above, so that folds also show at the edges, and lit from the top left
    static constexpr float Tilt = 0.3f;
    static constexpr float Darkest = 0.45f;
    static constexpr FVector2 ToLight = FVector2(-0.6f, 0.8f);
    const TArray<FVector> Normals = GetNormals(Shape, Points);
    const float Held = Plane.GetDepth(Points[0]);
    const TSharedPtr<FSpritePose> Pose = MakeShared<FSpritePose>();
    Pose->Columns = Columns;
    Pose->Rows = Shape.Corners.Num() / Columns;
    Pose->Points.Reserve(Shape.Corners.Num());
    Pose->Shades.Reserve(Shape.Corners.Num());
    for (const FClothShape::FCorner& Corner : Shape.Corners)
    {
        const FVector& Point = Points[Corner.Point];
        const FVector& Normal = Normals[Corner.Point];
        const float Facing = Plane.GetDepth(Normal) < 0.0f ? -1.0f : 1.0f;
        const float Lit = FVector2::DotProduct(Plane.ToPlane(Normal) * Facing, ToLight);
        Pose->Points.Add(Plane.ToPlane(Point) + FVector2(0.0f, (Plane.GetDepth(Point) - Held) * Tilt));
        Pose->Shades.Add(LMathLibrary::Clamp(1.0f + Lit * (1.0f - Darkest), Darkest, 1.0f));
    }
    return Pose;
}

TArray<FPosedCorner> LClothShapesLibrary::MakeCorners(const FClothShape& Shape, TArrayView<const FVector> Points, const FTransform& Transform)
{
    // In the space of the entity without its scale, then with it
    TArray<FVector> Local;
    Local.SetNum(Points.Num());
    const FQuat Back = Transform.Rotation.Inverse();
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        Local[Index] = Back.RotateVector(Points[Index] - Transform.Location);
    }
    const TArray<FVector> Normals = GetNormals(Shape, Local);
    TArray<FVector> Along;
    TArray<FVector> Aside;
    Along.SetNum(Points.Num());
    Aside.SetNum(Points.Num());
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        GetAxes(Shape, Local, Index, Normals[Index], Along[Index], Aside[Index]);
    }
    const FVector& Scale = Transform.Scale;
    const FVector Shrink(Scale.X != 0.0f ? 1.0f / Scale.X : 0.0f, Scale.Y != 0.0f ? 1.0f / Scale.Y : 0.0f, Scale.Z != 0.0f ? 1.0f / Scale.Z : 0.0f);
    TArray<FPosedCorner> Corners;
    Corners.SetNum(Shape.Corners.Num());
    for (int32 Index = 0; Index < Corners.Num(); ++Index)
    {
        const FClothShape::FCorner& Corner = Shape.Corners[Index];
        const int32 Point = Corner.Point;
        const auto Turn = [&Normals, &Along, &Aside, Point](const FVector& Way) { return Normals[Point] * Way.X + Along[Point] * Way.Y + Aside[Point] * Way.Z; };
        Corners[Index].Position = Local[Point] * Shrink;

        // Drawing divides a normal by the scale, and multiplies a tangent with it
        Corners[Index].Normal = (Turn(Corner.Normal) * Scale).GetSafeNormal();
        Corners[Index].Tangent = (Turn(Corner.Tangent) * Shrink).GetSafeNormal();
    }
    return Corners;
}

TArray<FVector> LClothShapesLibrary::GetNormals(const FClothShape& Shape, TArrayView<const FVector> Points)
{
    TArray<FVector> Normals;
    Normals.SetNum(Points.Num());
    for (FVector& Normal : Normals)
    {
        Normal = FVector::Zero();
    }
    for (int32 First = 0; First < Shape.Triangles.Num(); First += 3)
    {
        const int32 A = Shape.Triangles[First];
        const int32 B = Shape.Triangles[First + 1];
        const int32 C = Shape.Triangles[First + 2];
        const FVector Side = FVector::CrossProduct(Points[B] - Points[A], Points[C] - Points[A]);
        Normals[A] = Normals[A] + Side;
        Normals[B] = Normals[B] + Side;
        Normals[C] = Normals[C] + Side;
    }
    for (FVector& Normal : Normals)
    {
        Normal = Normal.GetSafeNormal();
    }
    return Normals;
}

void LClothShapesLibrary::GetAxes(const FClothShape& Shape, TArrayView<const FVector> Points, int32 Index, const FVector& Normal, FVector& OutAlong, FVector& OutAcross)
{
    const FVector Thread = Points[Shape.Beside[Index]] - Points[Index];
    OutAlong = (Thread - Normal * FVector::DotProduct(Thread, Normal)).GetSafeNormal();
    OutAcross = FVector::CrossProduct(Normal, OutAlong);
}
