#include "Rendering/Libraries/LWindFieldLibrary.h"

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Rendering/Types/RenderingTypes.h"

FVector LWindFieldLibrary::GetVelocity(const FRenderWind& Wind, const FVector& Place)
{
    const FVector2 At = (FVector2(Place.X, Place.Y) - Wind.Drift) * (1.0f / Wind.GustSize);
    const float Noise = 0.7f * GetGroundNoise(At) + 0.3f * GetGroundNoise(At * 2.7f);
    const float Speed = Wind.Speed * (1.0f + Wind.Gusts * LMathLibrary::Clamp((Noise - 0.5f) * 2.6f, -1.0f, 1.0f));
    FVector Air = FVector(Wind.Direction.X * Speed, Wind.Direction.Y * Speed, 0.0f);
    for (const FRenderWindSource& Source : Wind.Sources)
    {
        Air = Air + GetSourceVelocity(Source, Place);
    }
    return Air;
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

float LWindFieldLibrary::GetReach(const FRenderWind& Wind, const FWindSway& Sway, float Distance)
{
    const float Strength = GetMostStrength(Wind);
    return GetArm(Sway, Distance) * GetBend(Sway, Strength * MostSwing, Distance) + Sway.Flutter * Strength;
}

float LWindFieldLibrary::GetFreeReach(const FWindSway& Sway, float Distance)
{
    return GetArm(Sway, Distance) * GetFreeBend(Sway, Distance) * MostSwing + Sway.Flutter;
}

float LWindFieldLibrary::GetFastest(const FRenderWind& Wind, const FWindSway& Sway, float Distance)
{
    // The swings turn once, twice and three times as fast as their material says, and shaking up to seven times
    static constexpr float SwingTurns = 0.95f;
    static constexpr float FlutterTurns = 4.1f;
    const float Turn = 2.0f * LMathLibrary::Pi * Sway.Swings;
    const float Strength = GetMostStrength(Wind);
    const float Bend = GetBend(Sway, Strength, Distance);
    const float Passing = 4.0f * Wind.Gusts * Wind.Speed / Wind.GustSize;
    return GetArm(Sway, Distance) * Bend * (Turn * SwingTurns + Passing) + Sway.Flutter * Strength * Turn * FlutterTurns;
}

float LWindFieldLibrary::GetFarthest(const FWindSway& Sway, float Distance)
{
    // A hurricane is about twenty times the usual wind
    static constexpr float Hurricane = 20.0f;
    return (Sway.Bend > 0.0f ? GetArm(Sway, Distance) * MostBend : 0.0f) + Sway.Flutter * Hurricane;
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

float LWindFieldLibrary::GetMostStrength(const FRenderWind& Wind)
{
    // Only sources that touch add up
    float Most = 0.0f;
    for (const FRenderWindSource& Source : Wind.Sources)
    {
        float Together = 0.0f;
        for (const FRenderWindSource& Other : Wind.Sources)
        {
            Together += (Source.Place - Other.Place).Length() < Source.Radius + Other.Radius ? Other.Speed : 0.0f;
        }
        Most = LMathLibrary::Max(Most, Together);
    }
    return (Wind.Speed * (1.0f + Wind.Gusts) + Most) / UsualSpeed;
}

float LWindFieldLibrary::GetArm(const FWindSway& Sway, float Distance)
{
    return (Sway.HeldAt == EWindHold::Top ? 1.0f : 0.5f) * Distance;
}

float LWindFieldLibrary::GetFreeBend(const FWindSway& Sway, float Distance)
{
    // From degrees for each meter to radians for each centimeter
    return LMathLibrary::DegreesToRadians(Sway.Bend) * 0.01f * (Sway.HeldAt == EWindHold::Top ? HangLength : Distance);
}

float LWindFieldLibrary::GetBend(const FWindSway& Sway, float Force, float Distance)
{
    const float Wanted = GetFreeBend(Sway, Distance) * Force;
    return Wanted / (1.0f + Wanted / MostBend);
}
