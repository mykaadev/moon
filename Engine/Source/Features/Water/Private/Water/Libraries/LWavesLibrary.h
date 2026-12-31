#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"

// The waves that the shaders draw, for what moves with them. The numbers are those of Waves.slang
class LWavesLibrary final
{
public: // Functions
    LWavesLibrary() = delete;

    /** How far the waves are after Seconds, which start again after a while */
    [[nodiscard]] static float GetTime(double Seconds);

    /** How high the waves of water that looks like Look are at Along at Time, in centimeters; below 0 between two waves */
    [[nodiscard]] static float GetHeight(const FWaterLook& Look, FVector2 Along, float Time);
};
