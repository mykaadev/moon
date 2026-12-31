#include "Terrain/Objects/MTerrainVolumeMesher.h"

#include "Terrain/Libraries/LTerrainChunksLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"
#include "Terrain/Libraries/LTerrainVolumesLibrary.h"
#include "Terrain/Types/ETerrainVolumeUse.h"

/** How near a wall comes to a point of the grid, as a share of the line it crosses, so that no triangle gets too thin */
static constexpr float LeastShare = 0.01f;

/** How many points say which way a wall faces: the vertex itself, and two on each axis */
static constexpr int32 SlopePoints = 7;

/** How often the place of a wall on its line is worked out again */
static constexpr int32 WallSteps = 5;

/** How far apart those two are, as a share of a cell: on rough rock, and on smooth walls, where the edges are sharp */
static constexpr float RoughStep = 0.2f;
static constexpr float SmoothStep = 0.02f;

/** The surface bends sharply where the normals of neighbors have a smaller cosine between them */
static constexpr float SharpCosine = 0.7f;

/** How far a sharp edge may lie from the two vertices that it was found between, in cells */
static constexpr float SharpReach = 1.8f;

/** Planes meet in a point only when the volume between their normals is at least this */
static constexpr float LeastTurn = 0.05f;

/** A third side ends an edge when the volume between the normals is at least this; less is a side that bends */
static constexpr float CornerTurn = 0.4f;

/** True when Point is in the box of Place */
static bool IsIn(const FTerrainVolumePlace& Place, const FVector& Point)
{
    return Point.X >= Place.Min.X && Point.Y >= Place.Min.Y && Point.Z >= Place.Min.Z && Point.X <= Place.Max.X
        && Point.Y <= Place.Max.Y && Point.Z <= Place.Max.Z;
}

MTerrainVolumeMesher::MTerrainVolumeMesher(const FTerrainGround& InGround, int32 ChunkX, int32 ChunkY, int32 ChunkQuads)
    : Ground(InGround)
    , Set(*InGround.Volumes)
    , Quads(ChunkQuads)
    , FirstColumn(ChunkX * ChunkQuads)
    , FirstRow(ChunkY * ChunkQuads)
{
    FindSquares(ChunkX, ChunkY);
}

void MTerrainVolumeMesher::FindSquares(int32 ChunkX, int32 ChunkY)
{
    // With one square around the chunk, whose ground sets the points on the chunk's edge
    const FTerrainRect Rect = LTerrainChunksLibrary::GetChunkRect(Ground, ChunkX, ChunkY, Quads);
    const int32 Across = Rect.Columns - 1;
    const int32 Down = Rect.Rows - 1;
    FVector2 Min;
    FVector2 Max;
    LTerrainVolumesLibrary::GetBox(Ground, Rect, Min, Max);
    for (const FTerrainVolumePlace& Place : Set.Places)
    {
        if (LTerrainVolumesLibrary::Touches(Place, Min, Max))
        {
            Places.Add(&Place);
        }
    }
    if (Places.IsEmpty() || Across <= 0 || Down <= 0)
    {
        Places.Clear();
        return;
    }
    Squares.Column = Rect.Column;
    Squares.Row = Rect.Row;
    Squares.Columns = Across;
    Squares.Rows = Down;
    Touched.SetNum(Across * Down);
    Open.SetNum(Across * Down);
    const float Room = Set.Cell * 2.0f;
    float Lowest = LMathLibrary::MaxFloat;
    float Highest = -LMathLibrary::MaxFloat;
    for (int32 Square = 0; Square < Touched.Num(); ++Square)
    {
        const int32 Column = Rect.Column + Square % Across;
        const int32 Row = Rect.Row + Square / Across;
        FVector Low = LTerrainSurfaceLibrary::GetPoint(Ground, Column, Row);
        FVector High = Low;
        for (int32 Corner = 1; Corner < 4; ++Corner)
        {
            const FVector Point = LTerrainSurfaceLibrary::GetPoint(Ground, Column + (Corner & 1), Row + (Corner >> 1));
            Low = FVector::Min(Low, Point);
            High = FVector::Max(High, Point);
        }
        for (const FTerrainVolumePlace* const Place : Places)
        {
            if (!LTerrainVolumesLibrary::Touches(*Place, FVector2(Low.X, Low.Y), FVector2(High.X, High.Y)))
            {
                continue;
            }
            Touched[Square] = 1;
            Lowest = LMathLibrary::Min(Lowest, Place->Min.Z);
            Highest = LMathLibrary::Max(Highest, Place->Max.Z);
            if (Low.Z - Room <= Place->Max.Z && High.Z + Room >= Place->Min.Z)
            {
                Lowest = LMathLibrary::Min(Lowest, Low.Z - Room);
                Highest = LMathLibrary::Max(Highest, High.Z + Room);
            }
        }
    }
    if (Lowest > Highest)
    {
        Places.Clear();
        return;
    }
    FirstLayer = static_cast<int32>(LMathLibrary::Floor(Lowest / Set.Cell));
    Layers = static_cast<int32>(LMathLibrary::Ceil(Highest / Set.Cell)) - FirstLayer + 1;
}

void MTerrainVolumeMesher::SetColumn(int32 X, int32 Y)
{
    // On the triangles of the square that it lies in, or on their edge
    const int32 Finer = Set.Finer;
    const int32 SquareX = LMathLibrary::Min(X / Finer, Ground.Columns - 2);
    const int32 SquareY = LMathLibrary::Min(Y / Finer, Ground.Rows - 2);
    const FVector2 Share(static_cast<float>(X - SquareX * Finer) / static_cast<float>(Finer),
        static_cast<float>(Y - SquareY * Finer) / static_cast<float>(Finer));
    FColumn& Column = Columns[GetColumn(X, Y)];
    if (Finer == 1)
    {
        Column.Ground = LTerrainSurfaceLibrary::GetPoint(Ground, X, Y);
        Column.Normal = LTerrainSurfaceLibrary::GetNormal(Ground, X, Y);
        return;
    }
    const auto Mix = [&Share, SquareX, SquareY](const auto& Get)
    {
        return LTerrainSurfaceLibrary::Interpolate<FVector>(Get(SquareX, SquareY), Get(SquareX + 1, SquareY),
            Get(SquareX, SquareY + 1), Get(SquareX + 1, SquareY + 1), Share);
    };
    Column.Ground = Mix([this](int32 AtX, int32 AtY)
    {
        return LTerrainSurfaceLibrary::GetPoint(Ground, AtX, AtY);
    });
    Column.Normal = Mix([this](int32 AtX, int32 AtY)
    {
        return LTerrainSurfaceLibrary::GetNormal(Ground, AtX, AtY);
    }).GetSafeNormal();
}

void MTerrainVolumeMesher::FillField()
{
    const int32 Finer = Set.Finer;
    FirstX = Squares.Column * Finer;
    FirstY = Squares.Row * Finer;
    ColumnsAcross = Squares.Columns * Finer + 1;
    ColumnsDown = Squares.Rows * Finer + 1;
    Columns.SetNum(ColumnsAcross * ColumnsDown);
    int32 Used = 0;
    for (int32 Square = 0; Square < Touched.Num(); ++Square)
    {
        const int32 X = Square % Squares.Columns * Finer;
        const int32 Y = Square / Squares.Columns * Finer;
        for (int32 Each = 0; Touched[Square] != 0 && Each < (Finer + 1) * (Finer + 1); ++Each)
        {
            const int32 Column = (Y + Each / (Finer + 1)) * ColumnsAcross + X + Each % (Finer + 1);
            if (!Columns[Column].bUsed)
            {
                Columns[Column].bUsed = true;
                Columns[Column].First = Used * Layers;
                ++Used;
                SetColumn(FirstX + Column % ColumnsAcross, FirstY + Column / ColumnsAcross);
            }
        }
    }
    Solid.SetNum(Used * Layers);
    Changed.SetNum(Used * Layers);
    TArray<FVector> Points;
    TArray<float> Distances;
    for (int32 Column = 0; Column < Columns.Num(); ++Column)
    {
        const FColumn& At = Columns[Column];
        if (!At.bUsed)
        {
            continue;
        }
        float* const Field = &Solid[At.First];
        for (int32 Layer = 0; Layer < Layers; ++Layer)
        {
            Field[Layer] = At.Ground.Z - static_cast<float>(FirstLayer + Layer) * Set.Cell;
        }
        for (int32 Index = 0; Index < Places.Num(); ++Index)
        {
            const FTerrainVolumePlace& Place = *Places[Index];
            const bool bIn = At.Ground.X >= Place.Min.X && At.Ground.X <= Place.Max.X && At.Ground.Y >= Place.Min.Y
                && At.Ground.Y <= Place.Max.Y;
            if (!bIn)
            {
                continue;
            }
            const int32 First = LMathLibrary::Max(static_cast<int32>(LMathLibrary::Ceil(Place.Min.Z / Set.Cell)) - FirstLayer, 0);
            const int32 Last = LMathLibrary::Min(static_cast<int32>(LMathLibrary::Floor(Place.Max.Z / Set.Cell)) - FirstLayer, Layers - 1);
            Points.Clear();
            for (int32 Layer = First; Layer <= Last; ++Layer)
            {
                Points.Add(FVector(At.Ground.X, At.Ground.Y, static_cast<float>(FirstLayer + Layer) * Set.Cell));
            }
            LTerrainVolumesLibrary::Measure(Place, Set.Cell, Points, Distances);
            for (int32 Layer = First; Layer <= Last; ++Layer)
            {
                float Kept = 1.0f;
                const float Next = LTerrainVolumesLibrary::Combine(Place.Values, Field[Layer], Distances[Layer - First], Kept);
                if (Next != Field[Layer])
                {
                    Field[Layer] = Next;
                    Changed[At.First + Layer] = 1;
                }
            }
        }
    }
}

float MTerrainVolumeMesher::GetDepth(const FCorner& Corner) const
{
    return Columns[Corner.Column].Ground.Z - static_cast<float>(Corner.Layer) * Set.Cell;
}

bool MTerrainVolumeMesher::IsPlain(int32 A, int32 B) const
{
    // Every point from just below the lower end of the ground's line to just above the higher one
    const float HeightA = Columns[A].Ground.Z;
    const float HeightB = Columns[B].Ground.Z;
    const int32 First = static_cast<int32>(LMathLibrary::Floor(LMathLibrary::Min(HeightA, HeightB) / Set.Cell)) - 1 - FirstLayer;
    const int32 Last = static_cast<int32>(LMathLibrary::Floor(LMathLibrary::Max(HeightA, HeightB) / Set.Cell)) + 1 - FirstLayer;
    for (int32 Layer = LMathLibrary::Max(First, 0); Layer <= LMathLibrary::Min(Last, Layers - 1); ++Layer)
    {
        if (Changed[Columns[A].First + Layer] != 0 || Changed[Columns[B].First + Layer] != 0)
        {
            return false;
        }
    }
    return true;
}

bool MTerrainVolumeMesher::IsOpen(int32 X, int32 Y) const
{
    const int32 Column = X - Squares.Column;
    const int32 Row = Y - Squares.Row;
    return Column >= 0 && Row >= 0 && Column < Squares.Columns && Row < Squares.Rows
        && Open[Row * Squares.Columns + Column] != 0;
}

void MTerrainVolumeMesher::FindOpen()
{
    const int32 Finer = Set.Finer;
    for (int32 Square = 0; Square < Touched.Num(); ++Square)
    {
        if (Touched[Square] == 0)
        {
            continue;
        }
        const int32 X = Square % Squares.Columns * Finer;
        const int32 Y = Square / Squares.Columns * Finer;
        for (int32 Each = 0; Each < Finer * Finer && Open[Square] == 0; ++Each)
        {
            const int32 TopLeft = (Y + Each / Finer) * ColumnsAcross + X + Each % Finer;
            const int32 BottomLeft = TopLeft + ColumnsAcross;
            const bool bPlain = IsPlain(TopLeft, TopLeft + 1) && IsPlain(TopLeft, BottomLeft)
                && IsPlain(TopLeft + 1, BottomLeft) && IsPlain(TopLeft + 1, BottomLeft + 1)
                && IsPlain(BottomLeft, BottomLeft + 1);
            Open[Square] = bPlain ? 0 : 1;
        }
    }
}

void MTerrainVolumeMesher::Build(FMeshData& Data, const FVector& Origin)
{
    Mesh = &Data;
    MeshOrigin = Origin;
    FillField();
    FindOpen();
    for (int32 Row = FirstRow; Row < LMathLibrary::Min(FirstRow + Quads, Ground.Rows - 1); ++Row)
    {
        for (int32 Column = FirstColumn; Column < LMathLibrary::Min(FirstColumn + Quads, Ground.Columns - 1); ++Column)
        {
            if (!IsOpen(Column, Row) && !LTerrainSurfaceLibrary::IsHole(Ground, Column, Row))
            {
                AddPlainSquare(Column, Row);
            }
            if (Touched[(Row - Squares.Row) * Squares.Columns + Column - Squares.Column] != 0)
            {
                AddOpenSquare(Column, Row);
            }
        }
    }
    PlaceWalls();
    FinishWalls();
    AddPolygons();

    // What most corners of a triangle show, it shows; the ground comes first
    TArray<TArray<uint32>> Groups;
    Groups.SetNum(Set.Surfaces.Num() + 1);
    for (int32 Corner = 0; Corner < Triangles.Num(); Corner += 3)
    {
        const int32 First = Surfaces[Triangles[Corner]];
        const int32 Second = Surfaces[Triangles[Corner + 1]];
        const int32 Third = Surfaces[Triangles[Corner + 2]];
        const int32 Surface = Second == Third ? Second : First;
        TArray<uint32>& Group = Groups[Surface == 0 ? 0 : Set.Surfaces.Find(Surface) + 1];
        Group.Append(&Triangles[Corner], 3);
    }
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        if (Groups[Index].IsEmpty())
        {
            continue;
        }
        FMeshSection Section;
        Section.FirstIndex = static_cast<uint32>(Data.Indices.Num());
        Section.IndexCount = static_cast<uint32>(Groups[Index].Num());
        Section.Material = Index;
        Data.Indices.Append(Groups[Index]);
        Data.Sections.Add(Section);
    }
    for (int32 Index = 0; Index < Groups.Num(); ++Index)
    {
        Data.Materials.Add({});
    }
}

FVector2 MTerrainVolumeMesher::GetCoordinate(FVector2 Place) const
{
    return FVector2(Place.X / static_cast<float>((Ground.Columns - 1) * Set.Finer),
        Place.Y / static_cast<float>((Ground.Rows - 1) * Set.Finer));
}

uint32 MTerrainVolumeMesher::AddVertex(const FVector& Point, const FVector& Normal, FVector2 Place)
{
    FMeshVertex Vertex;
    Vertex.Position = Point - MeshOrigin;
    Vertex.Normal = Normal;
    Vertex.TextureCoordinate = GetCoordinate(Place);
    Mesh->Vertices.Add(Vertex);
    Surfaces.Add(0);
    Rough.Add(0);
    return static_cast<uint32>(Mesh->Vertices.Num() - 1);
}

uint32 MTerrainVolumeMesher::GetGroundVertex(int32 Column)
{
    if (const uint32* const Known = OnGround.Find(Column))
    {
        return *Known;
    }
    if (!Columns[Column].bUsed)
    {
        Columns[Column].bUsed = true;
        SetColumn(FirstX + Column % ColumnsAcross, FirstY + Column / ColumnsAcross);
    }
    const uint32 Vertex = AddVertex(Columns[Column].Ground, Columns[Column].Normal,
        FVector2(static_cast<float>(FirstX + Column % ColumnsAcross), static_cast<float>(FirstY + Column / ColumnsAcross)));
    OnGround.FindOrAdd(Column) = Vertex;
    return Vertex;
}

void MTerrainVolumeMesher::AddPlainSquare(int32 X, int32 Y)
{
    // The two triangles, each with the points of its outer edges, in the order of a front face seen from above
    const int32 Finer = Set.Finer;
    const auto At = [this, Finer, X, Y](int32 Right, int32 Down)
    {
        return GetGroundVertex(GetColumn(X * Finer + Right, Y * Finer + Down));
    };
    const auto AddEdge = [&At, Finer](TArray<uint32>& Rim, int32 FromX, int32 FromY, int32 ToX, int32 ToY, bool bFine)
    {
        const int32 Pieces = bFine ? Finer : 1;
        for (int32 Piece = 0; Piece < Pieces; ++Piece)
        {
            const int32 Along = Piece * Finer / Pieces;
            Rim.Add(At(FromX * Finer + (ToX - FromX) * Along, FromY * Finer + (ToY - FromY) * Along));
        }
    };
    TArray<uint32> Rim;
    AddEdge(Rim, 0, 0, 0, 1, IsOpen(X - 1, Y));
    AddEdge(Rim, 0, 1, 1, 0, false);
    AddEdge(Rim, 1, 0, 0, 0, IsOpen(X, Y - 1));
    AddFan(Rim);
    Rim.Clear();
    AddEdge(Rim, 1, 1, 1, 0, IsOpen(X + 1, Y));
    AddEdge(Rim, 1, 0, 0, 1, false);
    AddEdge(Rim, 0, 1, 1, 1, IsOpen(X, Y + 1));
    AddFan(Rim);
}

void MTerrainVolumeMesher::AddFan(const TArray<uint32>& Rim)
{
    if (Rim.Num() == 3)
    {
        Triangles.Append(Rim);
        return;
    }

    // Around a point in the middle, so that no triangle is flat
    FVector Point;
    FVector Normal;
    FVector2 Coordinate;
    for (const uint32 Index : Rim)
    {
        const FMeshVertex& Vertex = Mesh->Vertices[static_cast<int32>(Index)];
        Point += Vertex.Position;
        Normal += Vertex.Normal;
        Coordinate += Vertex.TextureCoordinate;
    }
    const float Count = static_cast<float>(Rim.Num());
    const uint32 Middle = AddVertex(Point / Count + MeshOrigin, Normal.GetSafeNormal(), FVector2());
    Mesh->Vertices.Last().TextureCoordinate = Coordinate / Count;
    for (int32 Index = 0; Index < Rim.Num(); ++Index)
    {
        Triangles.Append(TArray<uint32>{Rim[Index], Rim[(Index + 1) % Rim.Num()], Middle});
    }
}

void MTerrainVolumeMesher::AddOpenSquare(int32 X, int32 Y)
{
    const int32 Finer = Set.Finer;
    const bool bHole = LTerrainSurfaceLibrary::IsHole(Ground, X, Y);
    const bool bOpen = IsOpen(X, Y);
    for (int32 Each = 0; Each < Finer * Finer; ++Each)
    {
        const int32 TopLeft = GetColumn(X * Finer + Each % Finer, Y * Finer + Each / Finer);
        const int32 TopRight = TopLeft + 1;
        const int32 BottomLeft = TopLeft + ColumnsAcross;
        const int32 BottomRight = BottomLeft + 1;
        AddPrism(TopLeft, BottomLeft, TopRight, bHole || !bOpen);
        AddPrism(BottomRight, TopRight, BottomLeft, bHole || !bOpen);
    }
}

void MTerrainVolumeMesher::AddPrism(int32 A, int32 B, int32 C, bool bHole)
{
    // Where the ground is plain, it stays one triangle, and only what lies elsewhere is laid through the points
    const bool bPlain = bHole || (IsPlain(A, B) && IsPlain(B, C) && IsPlain(A, C));
    if (bPlain && !bHole)
    {
        Triangles.Append(TArray<uint32>{GetGroundVertex(A), GetGroundVertex(B), GetGroundVertex(C)});
    }

    // Every prism is cut the same way seen from its lowest column on, so the cuts of neighbors meet
    int32 Order[3] = {A, B, C};
    if (Order[0] > Order[1])
    {
        Swap(Order[0], Order[1]);
    }
    if (Order[1] > Order[2])
    {
        Swap(Order[1], Order[2]);
    }
    if (Order[0] > Order[1])
    {
        Swap(Order[0], Order[1]);
    }
    for (int32 Layer = 0; Layer + 1 < Layers; ++Layer)
    {
        int32 InGround = 0;
        for (const int32 Column : Order)
        {
            InGround += (Solid[Columns[Column].First + Layer] > 0.0f ? 1 : 0) + (Solid[Columns[Column].First + Layer + 1] > 0.0f ? 1 : 0);
        }
        if (InGround == 0 || InGround == 6)
        {
            continue;
        }
        for (int32 Part = 0; Part < 3; ++Part)
        {
            // From the first column's lower point to the last one's upper point, going up in column Part
            FCorner Corners[4];
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                Corners[Corner].Column = Order[Corner <= Part ? Corner : Corner - 1];
                Corners[Corner].Layer = FirstLayer + Layer + (Corner <= Part ? 0 : 1);
            }
            bool bSolid[4];
            int32 Below = 0;
            for (int32 Corner = 0; Corner < 4; ++Corner)
            {
                bSolid[Corner] = Solid[GetPoint(Corners[Corner])] > 0.0f;
                Below += GetDepth(Corners[Corner]) > 0.0f ? 1 : 0;
            }
            const bool bGround = Below > 0 && Below < 4;
            if (!bPlain || !bGround)
            {
                AddTetrahedron(Corners, bSolid);
            }
        }
    }
}

FVector MTerrainVolumeMesher::GetGridPlace(const FCorner& Corner) const
{
    // Rows go toward +X and columns toward -Y
    return FVector(static_cast<float>(Corner.Column / ColumnsAcross), -static_cast<float>(Corner.Column % ColumnsAcross),
        static_cast<float>(Corner.Layer - FirstLayer));
}

void MTerrainVolumeMesher::AddTetrahedron(const FCorner (&Corners)[4], const bool (&bSolid)[4])
{
    int32 Inside[4];
    int32 Outside[4];
    int32 InsideCount = 0;
    int32 OutsideCount = 0;
    FVector Middle[2];
    for (int32 Corner = 0; Corner < 4; ++Corner)
    {
        (bSolid[Corner] ? Inside[InsideCount++] : Outside[OutsideCount++]) = Corner;
        Middle[bSolid[Corner] ? 0 : 1] += GetGridPlace(Corners[Corner]);
    }
    if (InsideCount == 0 || OutsideCount == 0)
    {
        return;
    }
    const FVector Out = Middle[1] / static_cast<float>(OutsideCount) - Middle[0] / static_cast<float>(InsideCount);

    // One corner apart from the others gives a triangle, two and two a square; going around it changes one end at a time
    FPolygon Found;
    Found.Sides = InsideCount == 2 ? 4 : 3;
    FVector Around[4];
    for (int32 Side = 0; Side < Found.Sides; ++Side)
    {
        const int32 From = InsideCount == 1 ? 0 : (InsideCount == 3 ? Side : (Side == 1 || Side == 2 ? 1 : 0));
        const int32 To = OutsideCount == 1 ? 0 : (OutsideCount == 3 ? Side : (Side >= 2 ? 1 : 0));
        const FCorner& First = Corners[Inside[From]];
        const FCorner& Second = Corners[Outside[To]];
        Found.Vertices[Side] = GetVertex(First, Second);
        Around[Side] = (GetGridPlace(First) + GetGridPlace(Second)) * 0.5f;
    }

    // A front face turns clockwise seen from outside
    const bool bTurned =
        FVector::DotProduct(FVector::CrossProduct(Around[1] - Around[0], Around[2] - Around[0]), Out) > 0.0f;
    if (bTurned)
    {
        Swap(Found.Vertices[1], Found.Vertices[Found.Sides - 1]);
    }
    Polygons.Add(Found);
}

TOptional<FVector> MTerrainVolumeMesher::Intersect(const FVector (&Points)[3], const FVector (&Normals)[3])
{
    const FVector Across = FVector::CrossProduct(Normals[1], Normals[2]);
    const float Turn = FVector::DotProduct(Normals[0], Across);
    if (LMathLibrary::Abs(Turn) < LeastTurn)
    {
        return {};
    }

    // Around the first point, where the numbers are small
    const float Second = FVector::DotProduct(Normals[1], Points[1] - Points[0]);
    const float Third = FVector::DotProduct(Normals[2], Points[2] - Points[0]);
    return Points[0]
        + (FVector::CrossProduct(Normals[2], Normals[0]) * Second + FVector::CrossProduct(Normals[0], Normals[1]) * Third) / Turn;
}

TOptional<MTerrainVolumeMesher::FSharp> MTerrainVolumeMesher::FindSharp(uint32 First, uint32 Second) const
{
    const FMeshVertex& A = Mesh->Vertices[static_cast<int32>(First)];
    const FMeshVertex& B = Mesh->Vertices[static_cast<int32>(Second)];
    const float Cosine = FVector::DotProduct(A.Normal, B.Normal);
    const bool bRough = Rough[static_cast<int32>(First)] != 0 || Rough[static_cast<int32>(Second)] != 0;
    if (bRough || First == Second || Cosine >= SharpCosine || Cosine <= -SharpCosine)
    {
        return {};
    }

    // The planes at both meet in a line. From each vertex the way to it lies in its own plane, away from the other normal
    const FVector Way = B.Position - A.Position;
    const float SineSquared = 1.0f - Cosine * Cosine;
    const FVector FromA = (B.Normal - A.Normal * Cosine) * (FVector::DotProduct(B.Normal, Way) / SineSquared);
    const FVector FromB = (A.Normal - B.Normal * Cosine) * (-FVector::DotProduct(A.Normal, Way) / SineSquared);
    const float LengthA = FromA.Length();
    const float LengthB = FromB.Length();
    const float Reach = Set.Cell * SharpReach;
    if (LengthA + LengthB <= 0.0f || LengthA > Reach || LengthB > Reach)
    {
        return {};
    }

    // On that line as far along as the way between the vertices is there
    const float Share = LengthA / (LengthA + LengthB);
    const FVector Point = EndEdge(A, B, A.Position + FromA + (Way + FromB - FromA) * Share);
    const FVector Straight = A.Position + Way * Share;
    FSharp Sharp;
    Sharp.Point = Point + MeshOrigin;
    const FVector2 Aside = LTerrainSurfaceLibrary::ToGrid(Ground, FVector2(Point.X, Point.Y))
        - LTerrainSurfaceLibrary::ToGrid(Ground, FVector2(Straight.X, Straight.Y));
    Sharp.Coordinate = A.TextureCoordinate + (B.TextureCoordinate - A.TextureCoordinate) * Share
        + GetCoordinate(Aside * static_cast<float>(Set.Finer));
    return Sharp;
}

FVector MTerrainVolumeMesher::EndEdge(const FMeshVertex& A, const FMeshVertex& B, const FVector& Point) const
{
    const bool bOuter = FVector::DotProduct(B.Position - A.Position, A.Normal) < 0.0f;
    FVector Found = Point;
    for (int32 Side = 0; Side < 2; ++Side)
    {
        // A cell away from the edge on this side, the side is still there, or a third one is
        const FMeshVertex& On = Side == 0 ? A : B;
        const FMeshVertex& Other = Side == 0 ? B : A;
        const FVector Probe = Found + Other.Normal * (bOuter ? -Set.Cell : Set.Cell);
        const float Depth = GetSolid(Probe);
        const FVector Growth = GetGrowth(Probe);
        const float Steepness = Growth.LengthSquared();
        const FVector Normal = -Growth.GetSafeNormal();
        const bool bThere = LMathLibrary::Abs(Depth) < Set.Cell * SmoothStep;
        if (bThere || Steepness < 0.01f
            || LMathLibrary::Abs(FVector::DotProduct(Normal, FVector::CrossProduct(On.Normal, Other.Normal))) < CornerTurn)
        {
            continue;
        }

        // A third side ends the edge where all three meet
        const FVector Third = Probe - Growth * (Depth / Steepness);
        const FVector Points[3] = {Found, Found, Third};
        const FVector Normals[3] = {On.Normal, Other.Normal, Normal};
        const TOptional<FVector> Corner = Intersect(Points, Normals);
        Found = Corner.IsSet() && (*Corner - Point).Length() < Set.Cell * SharpReach ? *Corner : Found;
    }
    return Found;
}

float MTerrainVolumeMesher::GetSolid(const FVector& Point) const
{
    bool bChanged = false;
    return LTerrainVolumesLibrary::Sample(Ground, Point + MeshOrigin, bChanged);
}

FVector MTerrainVolumeMesher::GetGrowth(const FVector& Point) const
{
    const float Step = Set.Cell * SmoothStep;
    const FVector X(Step, 0.0f, 0.0f);
    const FVector Y(0.0f, Step, 0.0f);
    const FVector Z(0.0f, 0.0f, Step);
    return FVector(GetSolid(Point + X) - GetSolid(Point - X), GetSolid(Point + Y) - GetSolid(Point - Y),
               GetSolid(Point + Z) - GetSolid(Point - Z))
        / (2.0f * Step);
}

uint32 MTerrainVolumeMesher::CopyVertex(const FSharp& Sharp, uint32 Vertex)
{
    const uint32 Copy = AddVertex(Sharp.Point, Mesh->Vertices[static_cast<int32>(Vertex)].Normal, FVector2());
    Mesh->Vertices.Last().TextureCoordinate = Sharp.Coordinate;
    Surfaces[static_cast<int32>(Copy)] = Surfaces[static_cast<int32>(Vertex)];
    return Copy;
}

uint32 MTerrainVolumeMesher::GetSharpVertex(const FSharp& Sharp, uint32 Vertex, uint32 Other)
{
    const uint64 Key = static_cast<uint64>(Vertex) << 32 | Other;
    if (const uint32* const Known = OnEdges.Find(Key))
    {
        return *Known;
    }
    const uint32 Made = CopyVertex(Sharp, Vertex);
    OnEdges.FindOrAdd(Key) = Made;
    return Made;
}

void MTerrainVolumeMesher::AddTriangles(const TArray<uint32>& Around)
{
    for (int32 Index = 1; Index + 1 < Around.Num(); ++Index)
    {
        if (Around[0] != Around[Index] && Around[Index] != Around[Index + 1] && Around[0] != Around[Index + 1])
        {
            Triangles.Append(TArray<uint32>{Around[0], Around[Index], Around[Index + 1]});
        }
    }
}

void MTerrainVolumeMesher::AddPolygons()
{
    for (const FPolygon& Polygon : Polygons)
    {
        TOptional<FSharp> Sharps[4];
        int32 Bent[4];
        int32 Count = 0;
        for (int32 Side = 0; Side < Polygon.Sides; ++Side)
        {
            // From the lower one on, so that the polygon on the other side finds the very same place
            const uint32 First = Polygon.Vertices[Side];
            const uint32 Second = Polygon.Vertices[(Side + 1) % Polygon.Sides];
            Sharps[Side] = FindSharp(LMathLibrary::Min(First, Second), LMathLibrary::Max(First, Second));
            if (Sharps[Side].IsSet())
            {
                Bent[Count++] = Side;
            }
        }
        if (Count == 2)
        {
            // The edge runs from one side to the other, and what lies beside it is flat
            for (int32 Half = 0; Half < 2; ++Half)
            {
                const int32 Start = Bent[Half];
                const int32 End = Bent[1 - Half];
                TArray<uint32> Around;
                Around.Add(GetSharpVertex(
                    *Sharps[Start], Polygon.Vertices[(Start + 1) % Polygon.Sides], Polygon.Vertices[Start]));
                for (int32 At = (Start + 1) % Polygon.Sides; At != End; At = (At + 1) % Polygon.Sides)
                {
                    Around.Add(Polygon.Vertices[At]);
                }
                Around.Add(Polygon.Vertices[End]);
                Around.Add(GetSharpVertex(
                    *Sharps[End], Polygon.Vertices[End], Polygon.Vertices[(End + 1) % Polygon.Sides]));
                AddTriangles(Around);
            }
        }
        else if (Count > 0)
        {
            AddCorner(Polygon, Sharps);
        }
        else
        {
            TArray<uint32> Around;
            Around.Append(Polygon.Vertices, Polygon.Sides);
            AddTriangles(Around);
        }
    }
}

void MTerrainVolumeMesher::AddCorner(const FPolygon& Polygon, const TOptional<FSharp> (&Sharps)[4])
{
    // Around a point in the middle: where the edges meet, or the end of the only one
    FSharp Middle;
    int32 Count = 0;
    FVector Points[3];
    FVector Normals[3];
    for (int32 Side = 0; Side < Polygon.Sides; ++Side)
    {
        if (Sharps[Side].IsSet())
        {
            const FMeshVertex& Vertex = Mesh->Vertices[static_cast<int32>(Polygon.Vertices[Side])];
            Points[LMathLibrary::Min(Count, 2)] = Vertex.Position + MeshOrigin;
            Normals[LMathLibrary::Min(Count, 2)] = Vertex.Normal;
            Middle.Point += Sharps[Side]->Point;
            Middle.Coordinate += Sharps[Side]->Coordinate;
            ++Count;
        }
    }
    Middle.Point = Middle.Point / static_cast<float>(Count);
    Middle.Coordinate = Middle.Coordinate / static_cast<float>(Count);
    if (Count > 2)
    {
        const TOptional<FVector> Corner = Intersect(Points, Normals);
        const bool bNear = Corner.IsSet() && (*Corner - Middle.Point).Length() < Set.Cell * SharpReach;
        Middle.Point = bNear ? *Corner : Middle.Point;
    }
    for (int32 Side = 0; Side < Polygon.Sides; ++Side)
    {
        const uint32 Vertex = Polygon.Vertices[Side];
        const uint32 Next = Polygon.Vertices[(Side + 1) % Polygon.Sides];
        if (Count == 1 && Sharps[Side].IsSet())
        {
            continue;
        }
        if (!Sharps[Side].IsSet())
        {
            AddTriangles({CopyVertex(Middle, Vertex), Vertex, Next});
            continue;
        }
        AddTriangles({CopyVertex(Middle, Vertex), Vertex, GetSharpVertex(*Sharps[Side], Vertex, Next)});
        AddTriangles({CopyVertex(Middle, Next), GetSharpVertex(*Sharps[Side], Next, Vertex), Next});
    }
}

uint32 MTerrainVolumeMesher::GetVertex(const FCorner& First, const FCorner& Second)
{
    // Always from the lower column on, and upward, so that both sides of a line find the same place on it
    const bool bSwap = First.Column > Second.Column || (First.Column == Second.Column && First.Layer > Second.Layer);
    const FCorner& From = bSwap ? Second : First;
    const FCorner& To = bSwap ? First : Second;
    const int32 FromPoint = GetPoint(From);
    const int32 ToPoint = GetPoint(To);
    const float FromDepth = GetDepth(From);
    const float ToDepth = GetDepth(To);
    const bool bGround =
        Changed[FromPoint] == 0 && Changed[ToPoint] == 0 && (FromDepth > 0.0f) != (ToDepth > 0.0f);
    if (bGround && (From.Column == To.Column || IsPlain(From.Column, To.Column)))
    {
        return GetGroundVertex(From.Column);
    }
    const uint64 Key = static_cast<uint64>(FromPoint) << 32 | static_cast<uint64>(ToPoint);
    if (const uint32* const Known = OnLines.Find(Key))
    {
        return *Known;
    }
    const float FromSolid = Solid[FromPoint];
    const float ToSolid = Solid[ToPoint];
    const float Crossing = FromSolid / (FromSolid - ToSolid);
    const float Share = bGround ? LMathLibrary::Clamp(Crossing, 0.0f, 1.0f) : LMathLibrary::Clamp(Crossing, LeastShare, 1.0f - LeastShare);
    const FColumn& FromColumn = Columns[From.Column];
    const FColumn& ToColumn = Columns[To.Column];
    const FVector Start(FromColumn.Ground.X, FromColumn.Ground.Y, static_cast<float>(From.Layer) * Set.Cell);
    const FVector End(ToColumn.Ground.X, ToColumn.Ground.Y, static_cast<float>(To.Layer) * Set.Cell);
    const FVector2 FromPlace(static_cast<float>(FirstX + From.Column % ColumnsAcross),
        static_cast<float>(FirstY + From.Column / ColumnsAcross));
    const FVector2 ToPlace(
        static_cast<float>(FirstX + To.Column % ColumnsAcross), static_cast<float>(FirstY + To.Column / ColumnsAcross));
    const FVector Point = Start + (End - Start) * Share;
    const FVector Normal = (FromColumn.Normal + (ToColumn.Normal - FromColumn.Normal) * Share).GetSafeNormal();
    const uint32 Vertex = AddVertex(Point, Normal, FromPlace + (ToPlace - FromPlace) * Share);
    if (!bGround)
    {
        // The ground's field grows downward, and against the slope of the ground
        FWall Wall;
        Wall.Vertex = Vertex;
        Wall.Point = Point;
        Wall.Ends[0] = Start;
        Wall.Ends[1] = End;
        Wall.Places[0] = FromPlace;
        Wall.Places[1] = ToPlace;
        Wall.Depths[0] = FromDepth;
        Wall.Depths[1] = ToDepth;
        Wall.Solids[0] = FromSolid;
        Wall.Solids[1] = ToSolid;
        Wall.Growth = Normal / -LMathLibrary::Max(Normal.Z, 0.05f);
        Walls.Add(Wall);
    }
    OnLines.FindOrAdd(Key) = Vertex;
    return Vertex;
}

void MTerrainVolumeMesher::PlaceWalls()
{
    TArray<float> Tried;
    Tried.SetNum(Walls.Num());
    TArray<FVector> Points;
    TArray<int32> Numbers;
    TArray<float> Distances;
    for (int32 Step = 0; Step <= WallSteps; ++Step)
    {
        for (int32 Index = 0; Index < Walls.Num(); ++Index)
        {
            // Where a straight line would cross, and every other time the middle, so that a bend cannot hold it up. The
            // last one is the place that stays, so it is never a middle
            FWall& Wall = Walls[Index];
            const float Crossing = Wall.Solids[0] / (Wall.Solids[0] - Wall.Solids[1]);
            const float Along = Step % 2 == 0 || Step == WallSteps ? LMathLibrary::Clamp(Crossing, 0.0f, 1.0f) : 0.5f;
            Tried[Index] = LMathLibrary::Lerp(Wall.Shares[0], Wall.Shares[1], Along);
            Wall.Point = Wall.Ends[0] + (Wall.Ends[1] - Wall.Ends[0]) * Tried[Index];
            Wall.Solid = LMathLibrary::Lerp(Wall.Depths[0], Wall.Depths[1], Tried[Index]);
        }
        if (Step == WallSteps)
        {
            break;
        }
        for (const FTerrainVolumePlace* const Place : Places)
        {
            Points.Clear();
            Numbers.Clear();
            for (int32 Index = 0; Index < Walls.Num(); ++Index)
            {
                if (IsIn(*Place, Walls[Index].Point))
                {
                    Points.Add(Walls[Index].Point);
                    Numbers.Add(Index);
                }
            }
            LTerrainVolumesLibrary::Measure(*Place, Set.Cell, Points, Distances);
            for (int32 Index = 0; Index < Numbers.Num(); ++Index)
            {
                float Kept = 1.0f;
                float& Field = Walls[Numbers[Index]].Solid;
                Field = LTerrainVolumesLibrary::Combine(Place->Values, Field, Distances[Index], Kept);
            }
        }
        for (int32 Index = 0; Index < Walls.Num(); ++Index)
        {
            FWall& Wall = Walls[Index];
            const int32 End = (Wall.Solid > 0.0f) == (Wall.Solids[0] > 0.0f) ? 0 : 1;
            Wall.Shares[End] = Tried[Index];
            Wall.Solids[End] = Wall.Solid;
        }
    }
    for (int32 Index = 0; Index < Walls.Num(); ++Index)
    {
        FWall& Wall = Walls[Index];
        const float Share = LMathLibrary::Clamp(Tried[Index], LeastShare, 1.0f - LeastShare);
        Wall.Point = Wall.Ends[0] + (Wall.Ends[1] - Wall.Ends[0]) * Share;
        Wall.Solid = LMathLibrary::Lerp(Wall.Depths[0], Wall.Depths[1], Share);
        FMeshVertex& Vertex = Mesh->Vertices[static_cast<int32>(Wall.Vertex)];
        Vertex.Position = Wall.Point - MeshOrigin;
        Vertex.TextureCoordinate = GetCoordinate(Wall.Places[0] + (Wall.Places[1] - Wall.Places[0]) * Share);
    }
}

void MTerrainVolumeMesher::FinishWalls()
{
    TArray<float> Distances;
    for (const FTerrainVolumePlace* const Place : Places)
    {
        const float Step = Set.Cell * (Place->Values.Roughness > 0.0f ? RoughStep : SmoothStep);
        for (FWall& Wall : Walls)
        {
            const FVector& Point = Wall.Point;
            if (!IsIn(*Place, Point))
            {
                continue;
            }
            const FVector Around[SlopePoints] = {Point, Point + FVector(Step, 0.0f, 0.0f), Point - FVector(Step, 0.0f, 0.0f),
                Point + FVector(0.0f, Step, 0.0f), Point - FVector(0.0f, Step, 0.0f), Point + FVector(0.0f, 0.0f, Step),
                Point - FVector(0.0f, 0.0f, Step)};
            LTerrainVolumesLibrary::Measure(*Place, Set.Cell, Around, Distances);
            float Kept = 1.0f;
            Wall.Solid = LTerrainVolumesLibrary::Combine(Place->Values, Wall.Solid, Distances[0], Kept);
            const FVector Growth =
                FVector(Distances[1] - Distances[2], Distances[3] - Distances[4], Distances[5] - Distances[6]) / (2.0f * Step);
            const float Sign = Place->Values.Use == ETerrainVolumeUse::Add ? -1.0f : 1.0f;
            Wall.Growth = Wall.Growth * Kept + Growth * (Sign * (1.0f - Kept));
            if (Kept < 0.5f)
            {
                Rough[static_cast<int32>(Wall.Vertex)] = Place->Values.Roughness > 0.0f ? 1 : 0;
                Surfaces[static_cast<int32>(Wall.Vertex)] = Place->Values.Surface;
            }
        }
    }
    for (const FWall& Wall : Walls)
    {
        const FVector Normal = -Wall.Growth.GetSafeNormal();
        if (!Normal.IsNearlyZero())
        {
            Mesh->Vertices[static_cast<int32>(Wall.Vertex)].Normal = Normal;
        }
    }
}
