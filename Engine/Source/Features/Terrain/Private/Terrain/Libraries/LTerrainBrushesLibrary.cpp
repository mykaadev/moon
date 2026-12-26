#include "Terrain/Libraries/LTerrainBrushesLibrary.h"

#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "Terrain/Libraries/LTerrainPaintsLibrary.h"
#include "Terrain/Libraries/LTerrainSculptsLibrary.h"
#include "Terrain/Libraries/LTerrainSurfaceLibrary.h"

/** How fast Smooth, Flatten and Erase work at full strength: the higher, the sooner they are done */
static constexpr float SettleRate = 8.0f;

/** The share of the radius that Smooth looks away for wide bumps */
static constexpr float SmoothReach = 0.12f;

/** The share of the radius that Noise moves the ground each second at full strength */
static constexpr float NoiseHeight = 0.5f;

/** The share of the radius between two touches of a stroke */
static constexpr float StrokeSpacing = 0.25f;

/** The longest that one touch works, in seconds, so a stroke does the same at any frame rate */
static constexpr float LongestTouch = 1.0f / 30.0f;

/** The most touches that one move of the mouse makes */
static constexpr int32 MostTouches = 256;

/** Over how many degrees paint fades out where the ground gets too steep or too flat for it */
static constexpr float SlopeFade = 5.0f;

FTerrainRect LTerrainBrushesLibrary::Apply(
    const FTerrainGround& Ground, const FTerrainBrush& Brush, const FTerrainStamp& Stamp, FTerrainSculpt& Sculpt)
{
    FWork Work = Gather(Ground, Brush, Stamp.Center);
    if (Work.Rect.IsEmpty() || Brush.Strength <= 0.0f || Stamp.Time <= 0.0f)
    {
        return FTerrainRect();
    }
    if (Brush.Kind == ETerrainBrush::Paint || Brush.Kind == ETerrainBrush::Unpaint)
    {
        Paint(Ground, Brush, Stamp, Work, Sculpt);
        return Work.Rect;
    }
    const TArray<FVector> Before = Work.Points;
    const FVector Push = Brush.Push == ETerrainPush::Up ? FVector::Up() : GetNormal(Ground, Stamp.Center, Brush.Radius);
    const float Rate = SettleRate * Brush.Strength * Stamp.Time;
    const float Move = Brush.Strength * Brush.Radius * Stamp.Time;
    TArray<FVector> Offsets = LTerrainSculptsLibrary::Read(Sculpt, Work.Rect);
    if (Brush.Kind == ETerrainBrush::Smooth)
    {
        // Wide bumps first, then what lies between neighbors
        const FVector2 Cell = LTerrainSurfaceLibrary::GetCellSize(Ground);
        const int32 Wide = LMathLibrary::RoundToInt(Brush.Radius * SmoothReach / LMathLibrary::Max(Cell.X, Cell.Y));
        if (Wide > 1)
        {
            Smooth(Work, Ground, Wide, Rate);
        }
        Smooth(Work, Ground, 1, Rate);
    }
    FNoiseSettings Bumps;
    Bumps.Scale = LMathLibrary::Max(Brush.NoiseScale, 1.0f);
    for (int32 Index = 0; Index < Work.Points.Num(); ++Index)
    {
        const float Weight = Work.Weights[Index];
        if (Weight <= 0.0f)
        {
            continue;
        }
        FVector& Point = Work.Points[Index];
        switch (Brush.Kind)
        {
        case ETerrainBrush::Raise:
            Point += Push * (Move * Weight);
            break;
        case ETerrainBrush::Lower:
            Point -= Push * (Move * Weight);
            break;
        case ETerrainBrush::Smooth:
            break;
        case ETerrainBrush::Flatten:
        {
            const FVector Facing = Brush.Push == ETerrainPush::Up ? FVector::Up() : Stamp.PlaneNormal;
            Point -= Facing * (FVector::DotProduct(Point - Stamp.PlanePoint, Facing) * GetShare(Rate, Weight));
            break;
        }
        case ETerrainBrush::Noise:
            Point += Push * (LNoiseLibrary::Sample(Bumps, Stamp.Seed, Point) * Move * NoiseHeight * Weight);
            break;
        case ETerrainBrush::Erase:
            Point -= Offsets[Index] * GetShare(Rate, Weight);
            break;
        case ETerrainBrush::Paint:
        case ETerrainBrush::Unpaint:
            break;
        }
    }
    for (int32 Index = 0; Index < Offsets.Num(); ++Index)
    {
        Offsets[Index] += Work.Points[Index] - Before[Index];

        // What is left of an erased sample is gone at once, so its tile can go too
        if (Brush.Kind == ETerrainBrush::Erase && Work.Weights[Index] > 0.0f && Offsets[Index].Length() < 0.1f)
        {
            Offsets[Index] = FVector::Zero();
        }
    }
    LTerrainSculptsLibrary::Write(Sculpt, Work.Rect, Offsets);
    return Work.Rect;
}

void LTerrainBrushesLibrary::Paint(const FTerrainGround& Ground, const FTerrainBrush& Brush, const FTerrainStamp& Stamp,
    const FWork& Work, FTerrainSculpt& Sculpt)
{
    const float Rate = SettleRate * Brush.Strength * Stamp.Time;
    const bool bEverySlope = Brush.Slope.X <= 0.0f && Brush.Slope.Y >= 90.0f;
    TArray<float> Shares;
    Shares.Reserve(Work.Weights.Num());
    for (int32 Index = 0; Index < Work.Weights.Num(); ++Index)
    {
        float Weight = Work.Weights[Index];
        if (Weight > 0.0f && !bEverySlope)
        {
            Weight *= GetSlopeShare(Brush.Slope, LTerrainSurfaceLibrary::GetNormal(Ground, Work.Rect.Column + Index % Work.Rect.Columns,
                Work.Rect.Row + Index / Work.Rect.Columns));
        }
        Shares.Add(GetShare(Rate, Weight));
    }

    // Each touch rounds by another chance, so a weak brush gets there too
    const uint64 Seed = HashCombine(HashCombine(Stamp.Seed, LMathLibrary::BitCast<uint32>(Stamp.Center.X)),
        HashCombine(LMathLibrary::BitCast<uint32>(Stamp.Center.Y), LTerrainPaintsLibrary::GetKey(Sculpt)));
    if (Brush.Kind == ETerrainBrush::Paint)
    {
        LTerrainPaintsLibrary::Cover(Sculpt, Work.Rect, Brush.Surface, Shares, Seed);
    }
    else
    {
        LTerrainPaintsLibrary::Uncover(Sculpt, Work.Rect, Shares, Seed);
    }
}

float LTerrainBrushesLibrary::GetSlopeShare(FVector2 Slope, const FVector& Normal)
{
    const float Steep = LMathLibrary::RadiansToDegrees(LMathLibrary::Acos(LMathLibrary::Clamp(Normal.Z, -1.0f, 1.0f)));
    const float Above = Slope.X <= 0.0f ? 1.0f : LMathLibrary::Clamp((Steep - Slope.X) / SlopeFade + 1.0f, 0.0f, 1.0f);
    const float Below = Slope.Y >= 90.0f ? 1.0f : LMathLibrary::Clamp((Slope.Y - Steep) / SlopeFade + 1.0f, 0.0f, 1.0f);
    return Above * Below;
}

void LTerrainBrushesLibrary::ApplyLine(
    FTerrainGround& Ground, const FTerrainBrush& Brush, const FVector& From, const FTerrainStamp& Stamp)
{
    const float Spacing = LMathLibrary::Max(Brush.Radius * StrokeSpacing, 1.0f);
    const float Wanted = LMathLibrary::Max((Stamp.Center - From).Length() / Spacing, Stamp.Time / LongestTouch - 0.01f);
    const int32 Touches =
        static_cast<int32>(LMathLibrary::Clamp(LMathLibrary::Ceil(Wanted), 1.0f, static_cast<float>(MostTouches)));
    FTerrainStamp Touch = Stamp;
    Touch.Time = Stamp.Time / static_cast<float>(Touches);
    for (int32 Index = 1; Index <= Touches; ++Index)
    {
        Touch.Center = From + (Stamp.Center - From) * (static_cast<float>(Index) / static_cast<float>(Touches));
        FTerrainSculpt Sculpt =
            Ground.Sculpt.IsValid() ? *Ground.Sculpt : FTerrainSculpt(Ground.Columns, Ground.Rows);
        (void)Apply(Ground, Brush, Touch, Sculpt);
        Ground.Sculpt = MakeShared<const FTerrainSculpt>(MoveTemp(Sculpt));
    }
}

float LTerrainBrushesLibrary::GetWeight(const FTerrainBrush& Brush, float Distance)
{
    const float Along = Distance / LMathLibrary::Max(Brush.Radius, 0.01f);
    const float Fade = LMathLibrary::Clamp(Brush.Falloff, 0.0f, 1.0f);
    if (Along >= 1.0f)
    {
        return 0.0f;
    }
    if (Along <= 1.0f - Fade)
    {
        return 1.0f;
    }
    const float Left = (1.0f - Along) / Fade;
    return Left * Left * (3.0f - 2.0f * Left);
}

FVector LTerrainBrushesLibrary::GetNormal(const FTerrainGround& Ground, const FVector& Center, float Radius)
{
    // Weighed toward the middle, so the push turns slowly as the brush moves
    FTerrainBrush Brush;
    Brush.Push = ETerrainPush::Normal;
    Brush.Radius = Radius;
    Brush.Falloff = 1.0f;
    const FWork Work = Gather(Ground, Brush, Center);
    FVector Sum;
    for (int32 Index = 0; Index < Work.Points.Num(); ++Index)
    {
        if (Work.Weights[Index] > 0.0f)
        {
            Sum += LTerrainSurfaceLibrary::GetNormal(Ground, Work.Rect.Column + Index % Work.Rect.Columns,
                       Work.Rect.Row + Index / Work.Rect.Columns)
                * Work.Weights[Index];
        }
    }
    const FVector Normal = Sum.GetSafeNormal();
    return Normal.IsNearlyZero() ? FVector::Up() : Normal;
}

FStringView LTerrainBrushesLibrary::GetName(ETerrainBrush Kind)
{
    switch (Kind)
    {
    case ETerrainBrush::Raise:
        return "Raise";
    case ETerrainBrush::Lower:
        return "Lower";
    case ETerrainBrush::Smooth:
        return "Smooth";
    case ETerrainBrush::Flatten:
        return "Flatten";
    case ETerrainBrush::Noise:
        return "Noise";
    case ETerrainBrush::Erase:
        return "Erase";
    case ETerrainBrush::Paint:
        return "Paint";
    case ETerrainBrush::Unpaint:
        return "Unpaint";
    }
    return "Raise";
}

TOptional<ETerrainBrush> LTerrainBrushesLibrary::FindKind(FStringView Name)
{
    for (const ETerrainBrush Kind : Kinds)
    {
        if (GetName(Kind).Equals(Name, ECaseSensitivity::Insensitive))
        {
            return Kind;
        }
    }
    return {};
}

LTerrainBrushesLibrary::FWork LTerrainBrushesLibrary::Gather(
    const FTerrainGround& Ground, const FTerrainBrush& Brush, const FVector& Center)
{
    FWork Work;
    if (LTerrainSurfaceLibrary::IsValid(Ground))
    {
        Work.Rect = LTerrainSurfaceLibrary::FindRect(Ground, Center, Brush.Radius);
    }
    if (Work.Rect.IsEmpty())
    {
        return Work;
    }
    Work.Points.Reserve(Work.Rect.Columns * Work.Rect.Rows);
    Work.Weights.Reserve(Work.Rect.Columns * Work.Rect.Rows);
    for (int32 Row = 0; Row < Work.Rect.Rows; ++Row)
    {
        for (int32 Column = 0; Column < Work.Rect.Columns; ++Column)
        {
            const FVector Point = LTerrainSurfaceLibrary::GetPoint(Ground, Work.Rect.Column + Column, Work.Rect.Row + Row);
            Work.Points.Add(Point);

            // Seen from above for a push up or down, so ground that rises under the brush does not leave it
            const FVector Away = Point - Center;
            const bool bFlat = Brush.Push == ETerrainPush::Up;
            Work.Weights.Add(GetWeight(Brush, bFlat ? FVector2(Away.X, Away.Y).Length() : Away.Length()));
        }
    }
    return Work;
}

void LTerrainBrushesLibrary::Smooth(FWork& Work, const FTerrainGround& Ground, int32 Step, float Rate)
{
    const FTerrainRect& Rect = Work.Rect;
    const TArray<FVector> From = Work.Points;
    const auto At = [&Rect, &From, &Ground](int32 Column, int32 Row)
    {
        const bool bInside = Column >= 0 && Row >= 0 && Column < Rect.Columns && Row < Rect.Rows;
        return bInside ? From[Row * Rect.Columns + Column]
                       : LTerrainSurfaceLibrary::GetPoint(Ground, Rect.Column + Column, Rect.Row + Row);
    };
    for (int32 Row = 0; Row < Rect.Rows; ++Row)
    {
        for (int32 Column = 0; Column < Rect.Columns; ++Column)
        {
            const int32 Index = Row * Rect.Columns + Column;
            if (Work.Weights[Index] <= 0.0f)
            {
                continue;
            }

            // Pairs on both sides, so flat ground stays still and the border does not creep inward
            FVector Sum;
            float Count = 0.0f;
            const int32 GridColumn = Rect.Column + Column;
            const int32 GridRow = Rect.Row + Row;
            if (GridColumn >= Step && GridColumn + Step < Ground.Columns)
            {
                Sum += At(Column - Step, Row) + At(Column + Step, Row);
                Count += 2.0f;
            }
            if (GridRow >= Step && GridRow + Step < Ground.Rows)
            {
                Sum += At(Column, Row - Step) + At(Column, Row + Step);
                Count += 2.0f;
            }
            if (Count == 0.0f)
            {
                continue;
            }
            FVector Move = (Sum / Count - From[Index]) * GetShare(Rate, Work.Weights[Index]);

            // Samples in even rows only drift sideways by rounding, which would make the ground lean by nothing
            Move.X = LMathLibrary::Abs(Move.X) < 0.01f ? 0.0f : Move.X;
            Move.Y = LMathLibrary::Abs(Move.Y) < 0.01f ? 0.0f : Move.Y;
            Work.Points[Index] += Move;
        }
    }
}

float LTerrainBrushesLibrary::GetShare(float Rate, float Weight)
{
    return 1.0f - LMathLibrary::Exp(-Rate * Weight);
}
