#include "Terrain/Modifiers/Data/FTerrainPatch.h"

#include "Terrain/Library/FTerrainPaints.h"

void FTerrainPatch::Paint(int32 Surface, int32 Index, float Share)
{
    if (Share <= 0.0f || Surface < 0 || Surface >= FTerrainPaints::MaxSurfaces)
    {
        return;
    }
    const int32 Count = Num();
    if (Weights.IsEmpty())
    {
        Weights.SetNum(FTerrainPaints::MaxSurfaces * Count);
    }
    const float Kept = 1.0f - FMath::Min(Share, 1.0f);
    for (int32 Each = 0; Each < FTerrainPaints::MaxSurfaces; ++Each)
    {
        Weights[Each * Count + Index] *= Kept;
    }
    Weights[Surface * Count + Index] += 1.0f - Kept;
}

FVector FTerrainPatch::GetNormal(int32 Index) const
{
    const int32 Column = Index % Rect.Columns;
    const int32 Row = Index / Rect.Columns;
    const auto At = [this](int32 X, int32 Y)
    {
        return Points[FMath::Clamp(Y, 0, Rect.Rows - 1) * Rect.Columns + FMath::Clamp(X, 0, Rect.Columns - 1)];
    };
    const FVector Along = At(Column, Row + 1) - At(Column, Row - 1);
    const FVector Across = At(Column + 1, Row) - At(Column - 1, Row);
    const FVector Normal = FVector::CrossProduct(Across, Along).GetSafeNormal();
    return Normal.IsNearlyZero() ? FVector::Up() : Normal;
}
