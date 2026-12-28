#include "Rendering/Libraries/LWindFieldLibrary.h"

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Rendering/Types/FWindGrid.h"
#include "Rendering/Types/RenderingTypes.h"

FVector LWindFieldLibrary::GetVelocity(const FRenderWind& Wind, const FVector& Place)
{
    const float Speed = GetOpenSpeed(Wind, FVector2(Place.X, Place.Y));
    FVector Air = FVector(Wind.Direction.X * Speed, Wind.Direction.Y * Speed, 0.0f);
    for (const FRenderWindSource& Source : Wind.Sources)
    {
        Air = Air + GetSourceVelocity(Source, Place);
    }
    for (int32 Index = 0; Index < 2; ++Index)
    {
        if (Wind.Grids[Index].IsValid())
        {
            Air = Air + GetGridChange(*Wind.Grids[Index], Place - Wind.Origin) * (Index == 0 ? 1.0f - Wind.GridShare : Wind.GridShare);
        }
    }
    return Air;
}

float LWindFieldLibrary::GetOpenSpeed(const FRenderWind& Wind, FVector2 Place)
{
    const FVector2 At = (Place - Wind.Drift) * (1.0f / Wind.GustSize);
    const float Noise = 0.7f * GetGroundNoise(At) + 0.3f * GetGroundNoise(At * 2.7f);
    return Wind.Speed * (1.0f + Wind.Gusts * LMathLibrary::Clamp((Noise - 0.5f) * 2.6f, -1.0f, 1.0f));
}

FVector LWindFieldLibrary::GetGridChange(const FWindGrid& Grid, const FVector& Place)
{
    // Between the middles of the cells around it
    static constexpr float Last = static_cast<float>(FWindGrid::Across - 1);
    const float Top = static_cast<float>(Grid.UsedFloors - 1);
    const float AtX = Place.X / FWindGrid::CellSize - 0.5f - static_cast<float>(Grid.First[0]);
    const float AtY = Place.Y / FWindGrid::CellSize - 0.5f - static_cast<float>(Grid.First[1]);
    const float Inside = LMathLibrary::Min(LMathLibrary::Min(AtX, AtY), Last - LMathLibrary::Max(AtX, AtY));
    if (!(Inside > 0.0f))
    {
        return FVector::Zero();
    }
    const int32 Column = static_cast<int32>(AtX);
    const int32 Row = static_cast<int32>(AtY);
    const float InX = AtX - static_cast<float>(Column);
    const float InY = AtY - static_cast<float>(Row);
    const int32 Lowest = Row * FWindGrid::Across + Column;
    const float* const Ground = Grid.Ground.GetData() + Lowest;
    const float Height = LMathLibrary::Lerp(LMathLibrary::Lerp(Ground[0], Ground[1], InX),
        LMathLibrary::Lerp(Ground[FWindGrid::Across], Ground[FWindGrid::Across + 1], InX), InY);
    const float Above = (Place.Z - Height) / FWindGrid::CellSize;
    const float AtZ = LMathLibrary::Max(Above - 0.5f, 0.0f);

    // Nothing below the ground, such as in a cave, where the grid does not reach
    const float Share = LMathLibrary::Clamp(LMathLibrary::Min(Inside, Top - AtZ) / FWindGrid::Fade, 0.0f, 1.0f)
        * LMathLibrary::Clamp(Above + 3.0f, 0.0f, 1.0f) * (Grid.Most / 32767.0f);
    if (!(Share > 0.0f))
    {
        return FVector::Zero();
    }
    const int32 Floor = static_cast<int32>(AtZ);
    const float InZ = AtZ - static_cast<float>(Floor);
    FVector Change;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const int32 StepX = Corner & 1;
        const int32 StepY = (Corner >> 1) & 1;
        const int32 StepZ = Corner >> 2;
        const FWindGrid::FChange& Cell =
            Grid.Changes[(Floor + StepZ) * FWindGrid::Columns + Lowest + StepY * FWindGrid::Across + StepX];
        const float Part = (StepX == 1 ? InX : 1.0f - InX) * (StepY == 1 ? InY : 1.0f - InY) * (StepZ == 1 ? InZ : 1.0f - InZ);
        Change = Change + FVector(static_cast<float>(Cell.X), static_cast<float>(Cell.Y), static_cast<float>(Cell.Z)) * Part;
    }
    return Change * Share;
}

FVector LWindFieldLibrary::GetSourceVelocity(const FRenderWindSource& Source, const FVector& Place)
{
    const FVector Away = Place - Source.Place;
    const float Distance = Away.Length();
    if (Distance >= Source.Radius)
    {
        return FVector::Zero();
    }
    const float Share = 1.0f - (Distance * Distance) / (Source.Radius * Source.Radius);
    if (Source.Flow == EWindFlow::Along)
    {
        return Source.Direction * (Source.Speed * Share);
    }

    // The middle of a blast or a whirl is still, and a tenth of the way out the air moves in full
    const FVector Way = Source.Flow == EWindFlow::Outward ? Away : FVector::CrossProduct(Source.Direction, Away);
    return Way * (Source.Speed * Share / LMathLibrary::Max(Way.Length(), 0.1f * Source.Radius));
}

float LWindFieldLibrary::GetFarthest(const FWindSway& Sway, float Distance)
{
    // A hurricane is about twenty times the usual wind
    static constexpr float Hurricane = 20.0f;
    const float Bent = Sway.HeldAt == EWindHold::Top ? MostBend : 0.5f * MostPushed;
    return (Sway.Bend > 0.0f ? Distance * Bent : 0.0f) + Sway.Flutter * Hurricane;
}

float LWindFieldLibrary::GetCellNumber(int32 Column, int32 Row)
{
    uint32 Hash = static_cast<uint32>(Column) * 374761393u + static_cast<uint32>(Row) * 668265263u;
    Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
    return static_cast<float>(Hash ^ (Hash >> 16)) * (1.0f / 4294967296.0f);
}

float LWindFieldLibrary::GetGroundNoise(FVector2 Place)
{
    const float Left = LMathLibrary::Floor(Place.X);
    const float Top = LMathLibrary::Floor(Place.Y);
    const int32 Column = static_cast<int32>(Left);
    const int32 Row = static_cast<int32>(Top);
    const float InX = Place.X - Left;
    const float InY = Place.Y - Top;
    const float ShareX = InX * InX * (3.0f - 2.0f * InX);
    const float ShareY = InY * InY * (3.0f - 2.0f * InY);
    return LMathLibrary::Lerp(LMathLibrary::Lerp(GetCellNumber(Column, Row), GetCellNumber(Column + 1, Row), ShareX),
        LMathLibrary::Lerp(GetCellNumber(Column, Row + 1), GetCellNumber(Column + 1, Row + 1), ShareX), ShareY);
}
