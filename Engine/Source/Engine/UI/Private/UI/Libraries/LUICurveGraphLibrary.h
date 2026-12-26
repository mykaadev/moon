#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FCurve.h"

// The part of a curve a graph shows
struct FUICurveRange final
{
    /** The first time shown */
    float MinTime = 0.0f;

    /** The last time shown */
    float MaxTime = 1.0f;

    /** The lowest value shown */
    float MinValue = 0.0f;

    /** The highest value shown */
    float MaxValue = 1.0f;
};

// What part of a curve a graph shows, and where a point of the curve lands in it
class LUICurveGraphLibrary final
{
public: // Functions
    LUICurveGraphLibrary() = delete;

    /** The keys' range with room around it, never empty */
    [[nodiscard]] static FUICurveRange Fit(const FCurve& Curve);

    /** Where the curve point (Time, Value) lands in a graph of Size */
    [[nodiscard]] static FVector2 ToGraph(const FUICurveRange& Range, FVector2 Size, float Time, float Value);

    /** The curve point at Point of a graph of Size */
    [[nodiscard]] static FVector2 ToCurve(const FUICurveRange& Range, FVector2 Size, FVector2 Point);

    /** The key within Reach of Mouse in a graph of Size, or -1 */
    [[nodiscard]] static int32 FindKey(const FCurve& Curve, const FUICurveRange& Range, FVector2 Size, FVector2 Mouse, float Reach);

    /** "1 key" or "N keys" for Curve */
    [[nodiscard]] static FString CountKeys(const FCurve& Curve);
};
