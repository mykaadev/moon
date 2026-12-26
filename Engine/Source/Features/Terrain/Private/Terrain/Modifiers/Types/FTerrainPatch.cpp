#include "Terrain/Modifiers/Types/FTerrainPatch.h"

#include "Terrain/Libraries/LTerrainPaintsLibrary.h"

void FTerrainPatch::Paint(int32 Surface, int32 Index, float Share)
{
    if (Share <= 0.0f || Surface < 0 || Surface >= LTerrainPaintsLibrary::MaxSurfaces)
    {
        return;
    }
    const int32 Count = Num();
    if (Weights.IsEmpty())
    {
        Weights.SetNum(LTerrainPaintsLibrary::MaxSurfaces * Count);
    }
    const float Kept = 1.0f - LMathLibrary::Min(Share, 1.0f);
    for (int32 Each = 0; Each < LTerrainPaintsLibrary::MaxSurfaces; ++Each)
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
        return Points[LMathLibrary::Clamp(Y, 0, Rect.Rows - 1) * Rect.Columns + LMathLibrary::Clamp(X, 0, Rect.Columns - 1)];
    };
    const FVector Along = At(Column, Row + 1) - At(Column, Row - 1);
    const FVector Across = At(Column + 1, Row) - At(Column - 1, Row);
    const FVector Normal = FVector::CrossProduct(Across, Along).GetSafeNormal();
    return Normal.IsNearlyZero() ? FVector::Up() : Normal;
}
