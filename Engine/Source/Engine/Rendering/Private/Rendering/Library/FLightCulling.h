#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FDrawList.h"

// Picks the point and spot lights a view draws, keeping the nearest to bound per-pixel cost
class FLightCulling final
{
public: // Functions
    FLightCulling() = delete;

    /** Keeps the nearest lights reaching the view, at most MaxLights; OutDropped counts the rest */
    static void Select(TArray<FDrawLight>& Lights, const TStaticArray<FPlane, 6>& Planes, int32& OutDropped);

    /** The smallest ball around the space Light reaches; XYZ is the center, W the radius */
    [[nodiscard]] static TStaticArray<float, 4> GetBounds(const FDrawLight& Light);

public: // Variables
    /** The most lights one view draws */
    static constexpr int32 MaxLights = 32;
};
