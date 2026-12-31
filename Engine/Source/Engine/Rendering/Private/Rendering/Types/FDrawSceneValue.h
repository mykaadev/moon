#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FVector.h"

// A scene value as the materials read it
struct FDrawSceneValue final
{
    /** The color or the vector; a number is there three times */
    FVector Value;

    /** 1 when the scene has it, 0 when each material shows its own instead */
    uint32 bGiven = 0;

    [[nodiscard]] bool operator==(const FDrawSceneValue& Other) const = default;
};
static_assert(sizeof(FDrawSceneValue) == 16, "The shaders of material graphs read 16 bytes per scene value");
