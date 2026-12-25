#include "Rendering/Library/FWindField.h"

#include "Materials/MaterialsTypes.h"
#include "Rendering/RenderingTypes.h"

FVector FWindField::GetVelocity(const FRenderWind& Wind, const FVector& Place)
{
    const FVector2 At = (FVector2(Place.X, Place.Y) - Wind.Drift) * (1.0f / Wind.GustSize);
    const float Noise = 0.7f * GetGroundNoise(At) + 0.3f * GetGroundNoise(At * 2.7f);
    const float Speed = Wind.Speed * (1.0f + Wind.Gusts * FMath::Clamp((Noise - 0.5f) * 2.6f, -1.0f, 1.0f));
    return FVector(Wind.Direction.X * Speed, Wind.Direction.Y * Speed, 0.0f);
}

float FWindField::GetReach(const FRenderWind& Wind, const FWindSway& Sway, float Distance)
{
    const float Strength = GetMostStrength(Wind);
    return GetArm(Sway, Distance) * GetBend(Sway, Strength * MostSwing, Distance) + Sway.Flutter * Strength;
}

float FWindField::GetFreeReach(const FWindSway& Sway, float Distance)
{
    return GetArm(Sway, Distance) * GetFreeBend(Sway, Distance) * MostSwing + Sway.Flutter;
}

float FWindField::GetFastest(const FRenderWind& Wind, const FWindSway& Sway, float Distance)
{
    // The swings turn once, twice and three times as fast as their material says, and shaking up to seven times
    static constexpr float SwingTurns = 0.95f;
    static constexpr float FlutterTurns = 4.1f;
    const float Turn = 2.0f * FMath::Pi * Sway.Swings;
    const float Strength = GetMostStrength(Wind);
    const float Bend = GetBend(Sway, Strength, Distance);
    const float Passing = 4.0f * Wind.Gusts * Wind.Speed / Wind.GustSize;
    return GetArm(Sway, Distance) * Bend * (Turn * SwingTurns + Passing) + Sway.Flutter * Strength * Turn * FlutterTurns;
}

float FWindField::GetFarthest(const FWindSway& Sway, float Distance)
{
    // A hurricane is about twenty times the usual wind
    static constexpr float Hurricane = 20.0f;
    return (Sway.Bend > 0.0f ? GetArm(Sway, Distance) * MostBend : 0.0f) + Sway.Flutter * Hurricane;
}

float FWindField::GetCellNumber(int32 Column, int32 Row)
{
    uint32 Hash = static_cast<uint32>(Column) * 374761393u + static_cast<uint32>(Row) * 668265263u;
    Hash = (Hash ^ (Hash >> 13)) * 1274126177u;
    return static_cast<float>(Hash ^ (Hash >> 16)) * (1.0f / 4294967296.0f);
}

float FWindField::GetGroundNoise(FVector2 Place)
{
    const float Left = FMath::Floor(Place.X);
    const float Top = FMath::Floor(Place.Y);
    const int32 Column = static_cast<int32>(Left);
    const int32 Row = static_cast<int32>(Top);
    const float InX = Place.X - Left;
    const float InY = Place.Y - Top;
    const float ShareX = InX * InX * (3.0f - 2.0f * InX);
    const float ShareY = InY * InY * (3.0f - 2.0f * InY);
    return FMath::Lerp(FMath::Lerp(GetCellNumber(Column, Row), GetCellNumber(Column + 1, Row), ShareX),
        FMath::Lerp(GetCellNumber(Column, Row + 1), GetCellNumber(Column + 1, Row + 1), ShareX), ShareY);
}

float FWindField::GetMostStrength(const FRenderWind& Wind)
{
    return Wind.Speed * (1.0f + Wind.Gusts) / UsualSpeed;
}

float FWindField::GetArm(const FWindSway& Sway, float Distance)
{
    return (Sway.HeldAt == EWindHold::Top ? 1.0f : 0.5f) * Distance;
}

float FWindField::GetFreeBend(const FWindSway& Sway, float Distance)
{
    // From degrees for each meter to radians for each centimeter
    return FMath::DegreesToRadians(Sway.Bend) * 0.01f * (Sway.HeldAt == EWindHold::Top ? HangLength : Distance);
}

float FWindField::GetBend(const FWindSway& Sway, float Force, float Distance)
{
    const float Wanted = GetFreeBend(Sway, Distance) * Force;
    return Wanted / (1.0f + Wanted / MostBend);
}
