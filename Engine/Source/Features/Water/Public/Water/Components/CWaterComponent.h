#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "Water/Types/WaterBodies.h"

// Water: a lake, a river, an ocean or a waterfall. It does not change the ground; a Terrain Modifier on the same entity
// digs its bed along the same Spline
struct MSTRUCT(DisplayName("Water")) CWaterComponent final
{
    /** The shape of its surface */
    MPROPERTY(EditAnywhere, Tooltip("The shape of its surface. A Lake and a River follow the entity's Spline"))
    TAnyOf<FWaterBody> Body = FWaterLake();

    /** How much higher the surface is than the entity or its spline; below 0 for lower */
    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("Raises the surface over the entity or its Spline. Below 0: lowers it, such as in a river bed"))
    float Level = 0.0f;

    /** Among the sprites of a 2D scene: over those of this order and of lower ones */
    MPROPERTY(EditAnywhere, Tooltip("In a 2D scene: it covers the sprites of this order and of lower ones"))
    int32 DrawOrder = 0;

    /** The color that deep water has */
    MPROPERTY(EditAnywhere, Tooltip("The color that deep water has. Brown for a muddy river"))
    FColor Color = FColor(24, 74, 72);

    /** How rough the surface is besides its waves: 0 for a mirror */
    MPROPERTY(EditAnywhere, Advanced, ClampMin(0.0f), ClampMax(1.0f), Tooltip("How rough the surface is besides its waves. 0 for a mirror"))
    float Roughness = 0.05f;

    /** What it looks like */
    MPROPERTY(EditAnywhere, Advanced)
    FWaterLook Look;

    /** True when both are the same water */
    [[nodiscard]] bool operator==(const CWaterComponent& Other) const = default;
};
