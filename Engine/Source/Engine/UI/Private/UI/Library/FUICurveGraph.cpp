#include "UI/Library/FUICurveGraph.h"

FUICurveRange FUICurveGraph::Fit(const FCurve& Curve)
{
    FUICurveRange Range;
    Curve.GetRange(Range.MinTime, Range.MaxTime, Range.MinValue, Range.MaxValue);
    // A single time or value gets room around it in proportion to its size
    const float TimeSpan = Range.MaxTime - Range.MinTime > 1.0e-4f ? Range.MaxTime - Range.MinTime : FMath::Max(FMath::Abs(Range.MaxTime), 1.0f);
    const float ValueSpan = Range.MaxValue - Range.MinValue > 1.0e-4f ? Range.MaxValue - Range.MinValue : FMath::Max(FMath::Abs(Range.MaxValue), 1.0f);
    Range.MinTime -= TimeSpan * 0.08f;
    Range.MaxTime = Range.MinTime + TimeSpan * 1.16f;
    Range.MinValue -= ValueSpan * 0.15f;
    Range.MaxValue = Range.MinValue + ValueSpan * 1.3f;
    return Range;
}

FVector2 FUICurveGraph::ToGraph(const FUICurveRange& Range, FVector2 Size, float Time, float Value)
{
    return FVector2((Time - Range.MinTime) / (Range.MaxTime - Range.MinTime) * Size.X,
        Size.Y - (Value - Range.MinValue) / (Range.MaxValue - Range.MinValue) * Size.Y);
}

FVector2 FUICurveGraph::ToCurve(const FUICurveRange& Range, FVector2 Size, FVector2 Point)
{
    return FVector2(Range.MinTime + Point.X / Size.X * (Range.MaxTime - Range.MinTime),
        Range.MinValue + (Size.Y - Point.Y) / Size.Y * (Range.MaxValue - Range.MinValue));
}

int32 FUICurveGraph::FindKey(const FCurve& Curve, const FUICurveRange& Range, FVector2 Size, FVector2 Mouse, float Reach)
{
    for (int32 Index = Curve.Keys.Num() - 1; Index >= 0; --Index)
    {
        const FVector2 Point = ToGraph(Range, Size, Curve.Keys[Index].Time, Curve.Keys[Index].Value);
        if ((Point - Mouse).Length() <= Reach)
        {
            return Index;
        }
    }
    return -1;
}

FString FUICurveGraph::CountKeys(const FCurve& Curve)
{
    return FString::Format("{} {}", Curve.Keys.Num(), Curve.Keys.Num() == 1 ? "key" : "keys");
}
