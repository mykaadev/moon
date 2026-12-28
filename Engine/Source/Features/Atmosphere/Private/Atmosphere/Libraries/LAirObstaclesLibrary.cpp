#include "Atmosphere/Libraries/LAirObstaclesLibrary.h"

#include "Atmosphere/Objects/MAirGrid.h"
#include "Atmosphere/Types/FAirTiles.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"

// How far above and below the eye the ground is looked for, and how far below it lies in a world without any, in centimeters
static constexpr float GroundReach = 20000.0f;
static constexpr float BelowEye = 800.0f;

// How far above the ground a block of cells begins, in centimeters: nothing closes a face without a line that is this high, and so
// the ground itself is seldom close
static constexpr float OffGround = 45.0f;

// How many of the four lines through a face have to meet something: a post or a trunk that is thinner than half a cell does not
// close it
static constexpr int32 EnoughLines = 3;

struct LAirObstaclesLibrary::FLook final
{
    /** The colliders */
    const SPhysics3DSubsystem& Physics;

    /** The camera, and how far the world's origin moved */
    FVector Eye;
    FVector Origin;

    /** Where to write */
    MAirGrid& Grid;
};

struct LAirObstaclesLibrary::FBlock final
{
    /** Constructor */
    FBlock(int32 InX, int32 InY, int32 InFloor, int32 InSize)
        : X(InX), Y(InY), Floor(InFloor), Size(InSize)
    {
    }

    /** The first column, row and floor */
    int32 X;
    int32 Y;
    int32 Floor;

    /** How many of each */
    int32 Size;
};

bool LAirObstaclesLibrary::Find(const SPhysics3DSubsystem& Physics, const FVector& Eye, const FVector& Origin, FAirTiles& Tiles,
    MAirGrid& Grid, MJobSystem* Jobs)
{
    ENGINE_TRACE_SCOPE("Wind.FindObstacles");
    const FLook Look = FLook(Physics, Eye, Origin, Grid);
    TArray<int32> Grounds;
    for (int32 Index = 0; Index < FAirTiles::Count; ++Index)
    {
        if (Tiles.Seen[Index] == FAirTiles::New)
        {
            Grounds.Add(Index);
        }
    }
    for (int32 Compared = 0; Compared < ComparedPerStep; ++Compared)
    {
        if (Tiles.Seen[Tiles.Next] > FAirTiles::Waits && Tiles.Seen[Tiles.Next] != GetNumber(Look, Tiles.Next, Tiles))
        {
            Grounds.Add(Tiles.Next);
        }
        Tiles.Next = (Tiles.Next + 1) % FAirTiles::Count;
    }

    // First the ground of all, as the faces lie above that of the tile beside too
    RunEach(Grounds, Jobs, [&Look, &Tiles](int32 Index)
    {
        FindGround(Look, Index, Tiles);
        Tiles.Seen[Index] = FAirTiles::Waits;
    });
    if (!Grounds.IsEmpty())
    {
        UseGround(Tiles.Ground, Eye.Z - Origin.Z - BelowEye, Grid);
    }
    TArray<int32> Waiting;
    for (int32 Index = 0; Index < FAirTiles::Count; ++Index)
    {
        if (Tiles.Seen[Index] == FAirTiles::Waits)
        {
            Waiting.Add(Index);
        }
    }
    if (Waiting.Num() > LookedPerStep && Waiting.Num() <= MostWaiting)
    {
        Waiting.SetNum(LookedPerStep);
    }
    TArray<uint8> Changed;
    Changed.SetNum(FAirTiles::Count, 0);
    RunEach(Waiting, Jobs, [&Look, &Tiles, &Changed](int32 Index)
    {
        const int32 X = Index % FAirTiles::Across * FAirTiles::Tile;
        const int32 Y = Index / FAirTiles::Across * FAirTiles::Tile;
        for (int32 Floor = 0; Floor < FWindGrid::Floors; Floor += FAirTiles::Tile)
        {
            Changed[Index] = FindFaces(Look, FBlock(X, Y, Floor, FAirTiles::Tile)) ? 1 : Changed[Index];
        }
        Tiles.Seen[Index] = GetNumber(Look, Index, Tiles);
    });
    return Changed.Contains(1);
}

void LAirObstaclesLibrary::MoveTiles(FAirTiles& Tiles, int32 X, int32 Y)
{
    static constexpr int32 Columns = FWindGrid::Across;
    TArray<float> Ground;
    Ground.SetNum(FWindGrid::Columns, FAirTiles::NoGround);
    for (int32 Index = 0; Index < Tiles.Ground.Num(); ++Index)
    {
        const int32 Column = Index % Columns + X * FAirTiles::Tile;
        const int32 Row = Index / Columns + Y * FAirTiles::Tile;
        if (Column >= 0 && Column < Columns && Row >= 0 && Row < Columns)
        {
            Ground[Index] = Tiles.Ground[Row * Columns + Column];
        }
    }
    Tiles.Ground = MoveTemp(Ground);

    TArray<uint64> Seen;
    Seen.SetNum(FAirTiles::Count, FAirTiles::New);
    for (int32 Index = 0; Index < Tiles.Seen.Num(); ++Index)
    {
        const int32 Column = Index % FAirTiles::Across + X;
        const int32 Row = Index / FAirTiles::Across + Y;
        if (Column >= 0 && Column < FAirTiles::Across && Row >= 0 && Row < FAirTiles::Across)
        {
            // What was at the first side has a tile before it now, and faces between the two
            const uint64 Was = Tiles.Seen[Row * FAirTiles::Across + Column];
            const bool bInside = (Column == 0 && X < 0) || (Row == 0 && Y < 0);
            Seen[Index] = bInside && Was != FAirTiles::New ? FAirTiles::Waits : Was;
        }
    }
    Tiles.Seen = MoveTemp(Seen);
}

void LAirObstaclesLibrary::RunEach(TArrayView<const int32> Tiles, MJobSystem* Jobs, const TFunction<void(int32)>& Work)
{
    const auto RunSome = [Tiles, &Work](int32 Begin, int32 End, int32)
    {
        for (int32 Index = Begin; Index < End; ++Index)
        {
            Work(Tiles[Index]);
        }
    };
    if (Jobs != nullptr && Tiles.Num() > MostWaiting)
    {
        Jobs->ParallelFor(Tiles.Num(), 1, RunSome);
    }
    else
    {
        RunSome(0, Tiles.Num(), 0);
    }
}

uint64 LAirObstaclesLibrary::GetNumber(const FLook& Look, int32 Tile, const FAirTiles& Tiles)
{
    // A meter more on each side, as the faces of a tile reach into the one before it, and the ground may lie lower than its middle
    static constexpr float Size = static_cast<float>(FAirTiles::Tile) * FWindGrid::CellSize;
    const TArray<float>& Ground = Look.Grid.GetGround();
    const int32 X = Tile % FAirTiles::Across * FAirTiles::Tile;
    const int32 Y = Tile / FAirTiles::Across * FAirTiles::Tile;
    float Lowest = LMathLibrary::MaxFloat;
    float Highest = -LMathLibrary::MaxFloat;
    for (int32 Index = 0; Index < FAirTiles::Tile * FAirTiles::Tile; ++Index)
    {
        // Where there is no ground, one may come at any height
        const int32 Column = (Y + Index / FAirTiles::Tile) * FWindGrid::Across + X + Index % FAirTiles::Tile;
        const float More = Tiles.Ground[Column] != FAirTiles::NoGround ? 0.0f : GroundReach;
        const float Height = More > 0.0f ? Look.Eye.Z - Look.Origin.Z : Ground[Column];
        Lowest = LMathLibrary::Min(Lowest, Height - More);
        Highest = LMathLibrary::Max(Highest, Height + More);
    }
    const float Top = Highest + static_cast<float>(FWindGrid::Floors) * FWindGrid::CellSize;
    const FVector Corner = FVector(static_cast<float>(Look.Grid.GetFirst(0) + X) * FWindGrid::CellSize,
        static_cast<float>(Look.Grid.GetFirst(1) + Y) * FWindGrid::CellSize, 0.0f) + Look.Origin;
    const FVector More = FVector::One() * FWindGrid::CellSize;
    const uint64 Number =
        Look.Physics.GetStillNumber(Corner + FVector(0.0f, 0.0f, Lowest) - More, Corner + FVector(Size, Size, Top) + More);
    return LMathLibrary::Max(Number, FAirTiles::Waits + 1);
}

void LAirObstaclesLibrary::FindGround(const FLook& Look, int32 Tile, FAirTiles& Tiles)
{
    for (int32 Index = 0; Index < FAirTiles::Tile * FAirTiles::Tile; ++Index)
    {
        const int32 Column = Tile % FAirTiles::Across * FAirTiles::Tile + Index % FAirTiles::Tile;
        const int32 Row = Tile / FAirTiles::Across * FAirTiles::Tile + Index / FAirTiles::Tile;
        const float X = (static_cast<float>(Look.Grid.GetFirst(0) + Column) + 0.5f) * FWindGrid::CellSize + Look.Origin.X;
        const float Y = (static_cast<float>(Look.Grid.GetFirst(1) + Row) + 0.5f) * FWindGrid::CellSize + Look.Origin.Y;

        // The lowest collider is the ground: houses and rocks stand on it
        const FVector From = FVector(X, Y, Look.Eye.Z + GroundReach);
        const TOptional<FVector> Met = Look.Physics.FindLastStill(From, FVector(X, Y, Look.Eye.Z - GroundReach));
        Tiles.Ground[Row * FWindGrid::Across + Column] = Met.IsSet() ? Met.GetValue().Z - Look.Origin.Z : FAirTiles::NoGround;
    }
}

void LAirObstaclesLibrary::UseGround(const TArray<float>& Found, float Without, MAirGrid& Grid)
{
    // Once from the first column to the last, and once back: each time, a column hears of the nearest ground from those it has passed
    static constexpr int32 Across = FWindGrid::Across;
    TArray<float>& Ground = Grid.GetGround();
    TArray<int32> Away;
    Away.SetNum(FWindGrid::Columns, 0);
    for (int32 Index = 0; Index < FWindGrid::Columns; ++Index)
    {
        const bool bGround = Found[Index] != FAirTiles::NoGround;
        Ground[Index] = bGround ? Found[Index] : Without;
        Away[Index] = bGround ? 0 : FWindGrid::Columns;
    }
    const auto Hear = [&Ground, &Away](int32 Index, int32 From)
    {
        if (Away[From] + 1 < Away[Index])
        {
            Away[Index] = Away[From] + 1;
            Ground[Index] = Ground[From];
        }
    };
    for (int32 Index = 0; Index < FWindGrid::Columns; ++Index)
    {
        Hear(Index, Index % Across > 0 ? Index - 1 : Index);
        Hear(Index, Index >= Across ? Index - Across : Index);
    }
    for (int32 Index = FWindGrid::Columns - 1; Index >= 0; --Index)
    {
        Hear(Index, Index % Across < Across - 1 ? Index + 1 : Index);
        Hear(Index, Index < FWindGrid::Columns - Across ? Index + Across : Index);
    }
}

bool LAirObstaclesLibrary::FindFaces(const FLook& Look, const FBlock& Block)
{
    // The box around the block and the cells before it, over the ground of all of them
    const TArray<float>& Ground = Look.Grid.GetGround();
    float Lowest = LMathLibrary::MaxFloat;
    float Highest = -LMathLibrary::MaxFloat;
    for (int32 Row = LMathLibrary::Max(Block.Y - 1, 0); Row < Block.Y + Block.Size; ++Row)
    {
        for (int32 Column = LMathLibrary::Max(Block.X - 1, 0); Column < Block.X + Block.Size; ++Column)
        {
            Lowest = LMathLibrary::Min(Lowest, Ground[Row * FWindGrid::Across + Column]);
            Highest = LMathLibrary::Max(Highest, Ground[Row * FWindGrid::Across + Column]);
        }
    }
    const FVector First = FVector(static_cast<float>(Look.Grid.GetFirst(0) + Block.X - 1),
        static_cast<float>(Look.Grid.GetFirst(1) + Block.Y - 1), static_cast<float>(LMathLibrary::Max(Block.Floor - 1, 0)));
    const float Size = static_cast<float>(Block.Size + 1);
    FVector Min = First * FWindGrid::CellSize + Look.Origin;
    FVector Max = Min + FVector(Size, Size, static_cast<float>(Block.Floor + Block.Size) - First.Z) * FWindGrid::CellSize;
    Min.Z += Lowest + (Block.Floor == 0 ? OffGround : 0.0f);
    Max.Z += Highest;
    const bool bClear =
        Look.Physics.IsClear(Min, Max) || Look.Physics.OverlapBox((Min + Max) * 0.5f, Max - Min, FQuat()).IsEmpty();
    bool bChanged = false;
    if (!bClear && Block.Size > 1)
    {
        const int32 Half = Block.Size / 2;
        for (int32 Part = 0; Part < 8; ++Part)
        {
            const FBlock Eighth = FBlock(Block.X + (Part & 1) * Half, Block.Y + ((Part >> 1) & 1) * Half, Block.Floor + (Part >> 2) * Half, Half);
            bChanged = FindFaces(Look, Eighth) || bChanged;
        }
        return bChanged;
    }
    for (int32 Floor = Block.Floor; Floor < Block.Floor + Block.Size; ++Floor)
    {
        for (int32 Row = Block.Y; Row < Block.Y + Block.Size; ++Row)
        {
            for (int32 Column = Block.X; Column < Block.X + Block.Size; ++Column)
            {
                const int32 Cell = Floor * FWindGrid::Columns + Row * FWindGrid::Across + Column;
                const bool bInside[3] = {Column > 0, Row > 0, Floor > 0};
                for (int32 Axis = 0; Axis < 3; ++Axis)
                {
                    const bool bOpen = bClear || !bInside[Axis] || !IsSolid(Look, Axis, Cell);
                    bChanged = Look.Grid.SetFace(Axis, Cell, bOpen) || bChanged;
                }
            }
        }
    }
    return bChanged;
}

bool LAirObstaclesLibrary::IsSolid(const FLook& Look, int32 Axis, int32 Cell)
{
    static constexpr int32 Steps[3] = {1, FWindGrid::Across, FWindGrid::Columns};
    const FVector From = GetMiddle(Look, Cell - Steps[Axis]);
    const FVector To = GetMiddle(Look, Cell);

    // Four lines, each through the middle of a quarter of the face, the upper ones first: near the ground, only those may miss it.
    // A line that begins inside a collider does not meet it, so each goes both ways
    static constexpr float Quarter = 0.25f * FWindGrid::CellSize;
    int32 Met = 0;
    for (int32 Line = 0; Line < 4 && Met + 4 - Line >= EnoughLines; ++Line)
    {
        const float One = (Line & 1) != 0 ? Quarter : -Quarter;
        const float Other = (Line & 2) != 0 ? -Quarter : Quarter;
        const FVector Aside = Axis == 0 ? FVector(0.0f, One, Other) : Axis == 1 ? FVector(One, 0.0f, Other) : FVector(One, Other, 0.0f);
        const bool bMet = Look.Physics.FindLastStill(From + Aside, To + Aside).IsSet()
            || Look.Physics.FindLastStill(To + Aside, From + Aside).IsSet();
        Met += bMet ? 1 : 0;
    }
    return Met >= EnoughLines;
}

FVector LAirObstaclesLibrary::GetMiddle(const FLook& Look, int32 Cell)
{
    const int32 Column = Cell % FWindGrid::Columns;
    const FVector At = FVector(static_cast<float>(Look.Grid.GetFirst(0) + Column % FWindGrid::Across),
        static_cast<float>(Look.Grid.GetFirst(1) + Column / FWindGrid::Across), static_cast<float>(Cell / FWindGrid::Columns));
    const FVector Middle = (At + FVector::One() * 0.5f) * FWindGrid::CellSize;
    return Middle + FVector(0.0f, 0.0f, Look.Grid.GetGround()[Column]) + Look.Origin;
}
