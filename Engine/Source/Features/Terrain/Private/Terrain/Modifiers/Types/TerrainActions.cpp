#include "Terrain/Modifiers/Types/TerrainActions.h"

#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "Terrain/Libraries/LTerrainBrushesLibrary.h"

/** The size of the bends of a ragged edge, as a number of times how far it wanders */
static constexpr float RaggedScale = 6.0f;

void FTerrainAction::Apply(FTerrainPatch&) const
{
}

void FTerrainRaiseAction::Apply(FTerrainPatch& Patch) const
{
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        Patch.Points[Index].Z += Height * Patch.Shares[Index];
    }
}

void FTerrainFlattenAction::Apply(FTerrainPatch& Patch) const
{
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const float Way = Patch.Heights[Index] + Offset - Patch.Points[Index].Z;
        if (Way < 0.0f ? bCut : bFill)
        {
            Patch.Points[Index].Z += Way * Patch.Shares[Index];
        }
    }
}

void FTerrainCarveAction::Apply(FTerrainPatch& Patch) const
{
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        // A round bed: steep at the edge of the area, flat in its middle
        const float In = LMathLibrary::Clamp(-Patch.Distances[Index] / LMathLibrary::Max(Bank, 1.0f), 0.0f, 1.0f);
        const float Bed = Patch.Heights[Index] - Depth * In * (2.0f - In);
        Patch.Points[Index].Z += LMathLibrary::Min(Bed - Patch.Points[Index].Z, 0.0f) * Patch.Shares[Index];
    }
}

void FTerrainNoiseAction::Apply(FTerrainPatch& Patch) const
{
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        if (Patch.Shares[Index] > 0.0f)
        {
            const FVector& Point = Patch.Points[Index];
            Patch.Points[Index].Z +=
                LNoiseLibrary::Sample(Noise, 0, FVector2(Point.X, Point.Y)) * Height * Patch.Shares[Index];
        }
    }
}

void FTerrainStampAction::Apply(FTerrainPatch& Patch) const
{
    const TSharedPtr<const FGrayImage>* const Found = Patch.Images != nullptr ? Patch.Images->Find(Image) : nullptr;
    if (Found == nullptr || !Found->IsValid() || (*Found)->Width < 2 || (*Found)->Height < 2)
    {
        return;
    }
    const FGrayImage& Gray = **Found;
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        const FVector2 Place = Patch.Places[Index];
        if (Patch.Shares[Index] <= 0.0f || Place.X < 0.0f || Place.Y < 0.0f || Place.X > 1.0f || Place.Y > 1.0f)
        {
            continue;
        }
        const float X = Place.X * static_cast<float>(Gray.Width - 1);
        const float Y = Place.Y * static_cast<float>(Gray.Height - 1);
        const int32 Left = LMathLibrary::Min(static_cast<int32>(X), Gray.Width - 2);
        const int32 Top = LMathLibrary::Min(static_cast<int32>(Y), Gray.Height - 2);
        const FVector2 Range(0.0f, Height);
        const float Across = X - static_cast<float>(Left);
        const float Upper =
            LMathLibrary::Lerp(Gray.GetHeight(Left, Top, Range), Gray.GetHeight(Left + 1, Top, Range), Across);
        const float Lower =
            LMathLibrary::Lerp(Gray.GetHeight(Left, Top + 1, Range), Gray.GetHeight(Left + 1, Top + 1, Range), Across);
        Patch.Points[Index].Z += LMathLibrary::Lerp(Upper, Lower, Y - static_cast<float>(Top)) * Patch.Shares[Index];
    }
}

void FTerrainTerraceAction::Apply(FTerrainPatch& Patch) const
{
    const float High = LMathLibrary::Max(Step, 1.0f);
    const float Sharp = 1.0f + LMathLibrary::Clamp(Sharpness, 0.0f, 1.0f) * 15.0f;
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        float& Height = Patch.Points[Index].Z;
        const float Steps = Height / High;
        const float Whole = LMathLibrary::Floor(Steps);
        const float Wanted = (Whole + LMathLibrary::Pow(Steps - Whole, Sharp)) * High;
        Height += (Wanted - Height) * Patch.Shares[Index];
    }
}

void FTerrainSmoothAction::Apply(FTerrainPatch& Patch) const
{
    const TArray<FVector> From = Patch.Points;
    const int32 Around = GetReach();
    const FTerrainRect& Rect = Patch.Rect;
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        if (Patch.Shares[Index] <= 0.0f)
        {
            continue;
        }

        // Pairs on both sides, so an even slope stays as it is up to the terrain's edge
        const int32 Column = Index % Rect.Columns;
        const int32 Row = Index / Rect.Columns;
        const int32 Wide = LMathLibrary::Min(Around, LMathLibrary::Min(Column, Rect.Columns - 1 - Column));
        const int32 Long = LMathLibrary::Min(Around, LMathLibrary::Min(Row, Rect.Rows - 1 - Row));
        float Sum = 0.0f;
        for (int32 Y = -Long; Y <= Long; ++Y)
        {
            for (int32 X = -Wide; X <= Wide; ++X)
            {
                Sum += From[Index + Y * Rect.Columns + X].Z;
            }
        }
        const float Mean = Sum / static_cast<float>((Wide * 2 + 1) * (Long * 2 + 1));
        Patch.Points[Index].Z += (Mean - From[Index].Z) * Patch.Shares[Index];
    }
}

void FTerrainPaintAction::Apply(FTerrainPatch& Patch) const
{
    FNoiseSettings Edge;
    Edge.Scale = LMathLibrary::Max(Ragged * RaggedScale, 1.0f);
    Edge.Octaves = 3;
    const bool bEverySlope = Slope.X <= 0.0f && Slope.Y >= 90.0f;
    for (int32 Index = 0; Index < Patch.Num(); ++Index)
    {
        float Share = Patch.Shares[Index];
        if (Seam > 0.0f || Ragged > 0.0f)
        {
            float Distance = Patch.Distances[Index];
            if (Ragged > 0.0f && Distance < Ragged + Seam)
            {
                const FVector& Point = Patch.Points[Index];
                Distance += LNoiseLibrary::Sample(Edge, 0, FVector2(Point.X, Point.Y)) * Ragged;
            }
            Share = LMathLibrary::Clamp(0.5f - Distance / LMathLibrary::Max(Seam, 1.0f), 0.0f, 1.0f);
        }
        if (Share > 0.0f && !bEverySlope)
        {
            Share *= LTerrainBrushesLibrary::GetSlopeShare(Slope, Patch.GetNormal(Index));
        }
        Patch.Paint(Surface - 1, Index, Share * Strength);
    }
}
