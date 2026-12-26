#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Terrain/Libraries/LAreasLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainVolumesLibrary.h"

/** Higher and lower than any ground, in centimeters */
static constexpr float HighestGround = 1.0e9f;

void LTerrainSurfaceLibrary::SetGrid(FTerrainGround& Ground, int32 Resolution)
{
    if (Ground.Sculpt.IsValid() && Ground.Sculpt->HasGrid())
    {
        Ground.Columns = Ground.Sculpt->Columns;
        Ground.Rows = Ground.Sculpt->Rows;
    }
    else if (Ground.Heights.IsValid())
    {
        Ground.Columns = Ground.Heights->Width;
        Ground.Rows = Ground.Heights->Height;
    }
    else
    {
        Ground.Columns = LMathLibrary::Max(Resolution, 2);
        Ground.Rows = Ground.Columns;
    }
}

bool LTerrainSurfaceLibrary::IsValid(const FTerrainGround& Ground)
{
    const FGrayImage* const Heights = Ground.Heights.Get();
    const bool bImage = Heights == nullptr
        || (Heights->Width >= 2 && Heights->Height >= 2 && Heights->Pixels.Num() == Heights->Width * Heights->Height
            && Ground.HeightRange.Y > Ground.HeightRange.X);
    const bool bSculpt = !Ground.Sculpt.IsValid()
        || (Ground.Sculpt->Columns == Ground.Columns && Ground.Sculpt->Rows == Ground.Rows);
    return bImage && bSculpt && Ground.Columns >= 2 && Ground.Rows >= 2 && Ground.Size.X > 0.0f && Ground.Size.Y > 0.0f;
}

FVector2 LTerrainSurfaceLibrary::GetCellSize(const FTerrainGround& Ground)
{
    return FVector2(Ground.Size.Y / static_cast<float>(LMathLibrary::Max(Ground.Columns - 1, 1)),
        Ground.Size.X / static_cast<float>(LMathLibrary::Max(Ground.Rows - 1, 1)));
}

float LTerrainSurfaceLibrary::GetBaseHeight(const FTerrainGround& Ground, int32 Column, int32 Row)
{
    const FGrayImage* const Heights = Ground.Heights.Get();
    if (Heights == nullptr)
    {
        return 0.0f;
    }
    if (Heights->Width == Ground.Columns && Heights->Height == Ground.Rows)
    {
        return Heights->GetHeight(Column, Row, Ground.HeightRange);
    }

    // The sculpt has another grid than the image, so the image is blended between its pixels
    const float X = static_cast<float>(Column) * static_cast<float>(Heights->Width - 1)
        / static_cast<float>(Ground.Columns - 1);
    const float Y =
        static_cast<float>(Row) * static_cast<float>(Heights->Height - 1) / static_cast<float>(Ground.Rows - 1);
    const int32 Left = LMathLibrary::Min(static_cast<int32>(X), Heights->Width - 2);
    const int32 Top = LMathLibrary::Min(static_cast<int32>(Y), Heights->Height - 2);
    const float Across = X - static_cast<float>(Left);
    const FVector2 Range = Ground.HeightRange;
    const float Upper =
        LMathLibrary::Lerp(Heights->GetHeight(Left, Top, Range), Heights->GetHeight(Left + 1, Top, Range), Across);
    const float Lower =
        LMathLibrary::Lerp(Heights->GetHeight(Left, Top + 1, Range), Heights->GetHeight(Left + 1, Top + 1, Range), Across);
    return LMathLibrary::Lerp(Upper, Lower, Y - static_cast<float>(Top));
}

FVector LTerrainSurfaceLibrary::GetBasePoint(const FTerrainGround& Ground, int32 Column, int32 Row)
{
    const FVector2 Cell = GetCellSize(Ground);
    const int32 X = LMathLibrary::Clamp(Column, 0, Ground.Columns - 1);
    const int32 Y = LMathLibrary::Clamp(Row, 0, Ground.Rows - 1);
    return FVector(-Ground.Size.X * 0.5f + static_cast<float>(Y) * Cell.Y,
        Ground.Size.Y * 0.5f - static_cast<float>(X) * Cell.X, GetBaseHeight(Ground, X, Y));
}

FVector LTerrainSurfaceLibrary::GetPoint(const FTerrainGround& Ground, int32 Column, int32 Row)
{
    const FVector Base = GetBasePoint(Ground, Column, Row);
    if (!Ground.Sculpt.IsValid())
    {
        return Base;
    }
    return Base
        + Ground.Sculpt->GetOffset(LMathLibrary::Clamp(Column, 0, Ground.Columns - 1), LMathLibrary::Clamp(Row, 0, Ground.Rows - 1));
}

FVector LTerrainSurfaceLibrary::GetNormal(const FTerrainGround& Ground, int32 Column, int32 Row)
{
    // From the samples around it, or from one side at the edges
    const FVector Along = GetPoint(Ground, Column, Row + 1) - GetPoint(Ground, Column, Row - 1);
    const FVector Across = GetPoint(Ground, Column + 1, Row) - GetPoint(Ground, Column - 1, Row);
    const FVector Normal = FVector::CrossProduct(Across, Along).GetSafeNormal();
    return Normal.IsNearlyZero() ? FVector::Up() : Normal;
}

bool LTerrainSurfaceLibrary::IsHole(const FTerrainGround& Ground, int32 Column, int32 Row)
{
    return Ground.Holes.IsValid() && Column >= 0 && Row >= 0 && Column < Ground.Columns - 1 && Row < Ground.Rows - 1
        && (*Ground.Holes)[Row * (Ground.Columns - 1) + Column] != 0;
}

FVector2 LTerrainSurfaceLibrary::ToGrid(const FTerrainGround& Ground, FVector2 Point)
{
    const FVector2 Cell = GetCellSize(Ground);
    return FVector2((Ground.Size.Y * 0.5f - Point.Y) / Cell.X, (Point.X + Ground.Size.X * 0.5f) / Cell.Y);
}

float LTerrainSurfaceLibrary::SampleHeight(const FTerrainGround& Ground, FVector2 Point)
{
    const FVector2 Grid = ToGrid(Ground, Point);
    const float X = LMathLibrary::Clamp(Grid.X, 0.0f, static_cast<float>(Ground.Columns - 1));
    const float Y = LMathLibrary::Clamp(Grid.Y, 0.0f, static_cast<float>(Ground.Rows - 1));
    const int32 Column = LMathLibrary::Min(static_cast<int32>(X), Ground.Columns - 2);
    const int32 Row = LMathLibrary::Min(static_cast<int32>(Y), Ground.Rows - 2);
    return Interpolate(GetPoint(Ground, Column, Row).Z, GetPoint(Ground, Column + 1, Row).Z,
        GetPoint(Ground, Column, Row + 1).Z, GetPoint(Ground, Column + 1, Row + 1).Z,
        FVector2(X - static_cast<float>(Column), Y - static_cast<float>(Row)));
}

FTerrainRect LTerrainSurfaceLibrary::FindRect(const FTerrainGround& Ground, const FVector& Center, float Radius)
{
    // Samples moved sideways can come from farther away, so the search widens by the farthest of all
    FTerrainRect Whole;
    Whole.Columns = Ground.Columns;
    Whole.Rows = Ground.Rows;
    const float Wide = Radius + (Ground.Sculpt.IsValid() ? LTerrainSculptsLibrary::GetReach(*Ground.Sculpt, Whole) : 0.0f);
    const FVector2 First = ToGrid(Ground, FVector2(Center.X - Wide, Center.Y + Wide));
    const FVector2 Last = ToGrid(Ground, FVector2(Center.X + Wide, Center.Y - Wide));
    const auto Fit = [](float Value, int32 Count)
    {
        return static_cast<int32>(LMathLibrary::Clamp(Value, -1.0f, static_cast<float>(Count)));
    };
    FTerrainRect Rect;
    Rect.Column = LMathLibrary::Max(Fit(LMathLibrary::Ceil(First.X), Ground.Columns), 0);
    Rect.Row = LMathLibrary::Max(Fit(LMathLibrary::Ceil(First.Y), Ground.Rows), 0);
    Rect.Columns = LMathLibrary::Min(Fit(LMathLibrary::Floor(Last.X), Ground.Columns), Ground.Columns - 1) - Rect.Column + 1;
    Rect.Rows = LMathLibrary::Min(Fit(LMathLibrary::Floor(Last.Y), Ground.Rows), Ground.Rows - 1) - Rect.Row + 1;
    return Rect;
}

TOptional<float> LTerrainSurfaceLibrary::Raycast(
    const FTerrainGround& Ground, const FVector& Start, const FVector& Direction, float MaxDistance)
{
    if (!IsValid(Ground))
    {
        return {};
    }
    static constexpr int32 Side = FTerrainTile::Side;
    const FVector Inverse = LMeshesLibrary::GetInverse(Direction);
    const FVector2 Cell = GetCellSize(Ground);
    float Nearest = MaxDistance;
    for (int32 Row = 0; Row < Ground.Rows - 1; Row += Side)
    {
        for (int32 Column = 0; Column < Ground.Columns - 1; Column += Side)
        {
            // Each block is seen from above first, which most lines miss, as its heights take longer to find
            FTerrainRect Rect;
            Rect.Column = Column;
            Rect.Row = Row;
            Rect.Columns = LMathLibrary::Min(Side, Ground.Columns - 1 - Column) + 1;
            Rect.Rows = LMathLibrary::Min(Side, Ground.Rows - 1 - Row) + 1;
            const float Reach = Ground.Sculpt.IsValid() ? LTerrainSculptsLibrary::GetReach(*Ground.Sculpt, Rect) : 0.0f;
            const FVector Low(-Ground.Size.X * 0.5f + static_cast<float>(Row) * Cell.Y - Reach,
                Ground.Size.Y * 0.5f - static_cast<float>(Column + Rect.Columns - 1) * Cell.X - Reach, -HighestGround);
            const FVector High(-Ground.Size.X * 0.5f + static_cast<float>(Row + Rect.Rows - 1) * Cell.Y + Reach,
                Ground.Size.Y * 0.5f - static_cast<float>(Column) * Cell.X + Reach, HighestGround);
            if (LMeshesLibrary::IntersectBox(Start, Inverse, Low, High, Nearest).IsSet())
            {
                RaycastBlock(Ground, Rect, Start, Direction, Nearest);
            }
        }
    }
    if (const TOptional<float> Wall = LTerrainVolumesLibrary::Raycast(Ground, Start, Direction, Nearest); Wall.IsSet())
    {
        Nearest = *Wall;
    }
    return Nearest < MaxDistance ? TOptional<float>(Nearest) : TOptional<float>();
}

void LTerrainSurfaceLibrary::RaycastBlock(const FTerrainGround& Ground, const FTerrainRect& Rect, const FVector& Start,
    const FVector& Direction, float& Nearest)
{
    TArray<FVector> Points;
    Points.Reserve(Rect.Columns * Rect.Rows);
    FVector Low = GetPoint(Ground, Rect.Column, Rect.Row);
    FVector High = Low;
    for (int32 Row = 0; Row < Rect.Rows; ++Row)
    {
        for (int32 Column = 0; Column < Rect.Columns; ++Column)
        {
            const FVector Point = GetPoint(Ground, Rect.Column + Column, Rect.Row + Row);
            Points.Add(Point);
            Low = FVector::Min(Low, Point);
            High = FVector::Max(High, Point);
        }
    }

    // The slack keeps a line that runs along the side of two blocks inside one of them
    static constexpr float BlockSlack = 1.0f;
    const FVector Slack(BlockSlack, BlockSlack, BlockSlack);
    const TOptional<float> Enter =
        LMeshesLibrary::IntersectBox(Start, LMeshesLibrary::GetInverse(Direction), Low - Slack, High + Slack, Nearest);
    if (!Enter.IsSet())
    {
        return;
    }

    // Measured from where the line enters the block: from afar, rounding would open gaps between the triangles
    const FVector Near = Start + Direction * *Enter;
    float FromNear = Nearest - *Enter;
    const auto Meet = [&Ground, &Near, &Direction, &FromNear](const FVector& A, const FVector& B, const FVector& C)
    {
        // What a cave took away, or an arch covers, lets the line through
        float Distance = FromNear;
        RaycastTriangle(A, B, C, Near, Direction, Distance);
        bool bChanged = false;
        if (Distance < FromNear && Ground.Volumes.IsValid())
        {
            (void)LTerrainVolumesLibrary::Sample(Ground, Near + Direction * Distance, bChanged);
        }
        FromNear = bChanged ? FromNear : Distance;
    };
    for (int32 Row = 0; Row < Rect.Rows - 1; ++Row)
    {
        for (int32 Column = 0; Column < Rect.Columns - 1; ++Column)
        {
            if (IsHole(Ground, Rect.Column + Column, Rect.Row + Row))
            {
                continue;
            }
            const int32 At = Row * Rect.Columns + Column;
            const FVector& TopRight = Points[At + 1];
            const FVector& BottomLeft = Points[At + Rect.Columns];
            Meet(Points[At], BottomLeft, TopRight);
            Meet(Points[At + Rect.Columns + 1], TopRight, BottomLeft);
        }
    }
    Nearest = LMathLibrary::Min(Nearest, *Enter + FromNear);
}

void LTerrainSurfaceLibrary::RaycastTriangle(const FVector& A, const FVector& B, const FVector& C, const FVector& Start,
    const FVector& Direction, float& Nearest)
{
    const FVector ToB = B - A;
    const FVector ToC = C - A;
    const FVector Side = FVector::CrossProduct(Direction, ToC);
    const float Facing = FVector::DotProduct(ToB, Side);
    if (Facing == 0.0f)
    {
        return;
    }

    // A little slack, so a line through the edge between two triangles meets one of them
    static constexpr float Slack = 1.0e-4f;
    const FVector FromA = Start - A;
    const float AlongB = FVector::DotProduct(FromA, Side) / Facing;
    const FVector Turned = FVector::CrossProduct(FromA, ToB);
    const float AlongC = FVector::DotProduct(Direction, Turned) / Facing;
    if (AlongB < -Slack || AlongC < -Slack || AlongB + AlongC > 1.0f + Slack)
    {
        return;
    }
    const float Distance = FVector::DotProduct(ToC, Turned) / Facing;
    if (Distance >= 0.0f && Distance < Nearest)
    {
        Nearest = Distance;
    }
}

TArray<uint8> LTerrainSurfaceLibrary::MakeHoles(const FTerrainGround& Ground, TArrayView<const FAreaCapsule> Areas)
{
    TArray<uint8> Holes;
    if (Areas.IsEmpty() || Ground.Columns < 2 || Ground.Rows < 2)
    {
        return Holes;
    }
    Holes.SetNum((Ground.Columns - 1) * (Ground.Rows - 1));
    bool bAny = false;
    for (int32 Row = 0; Row < Ground.Rows - 1; ++Row)
    {
        for (int32 Column = 0; Column < Ground.Columns - 1; ++Column)
        {
            // Halfway between the square's first and last corners
            const FVector Middle =
                (GetBasePoint(Ground, Column, Row) + GetBasePoint(Ground, Column + 1, Row + 1)) * 0.5f;
            for (const FAreaCapsule& Area : Areas)
            {
                if (LAreasLibrary::SignedDistance(Area, FVector2(Middle.X, Middle.Y)) < 0.0f)
                {
                    Holes[Row * (Ground.Columns - 1) + Column] = 1;
                    bAny = true;
                    break;
                }
            }
        }
    }
    if (!bAny)
    {
        Holes.Clear();
    }
    return Holes;
}
