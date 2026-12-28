#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "Terrain/Modifiers/Types/TerrainActions.h"
#include "Terrain/Modifiers/Types/TerrainAreas.h"

// Changes the ground of the terrain it is a child of, without touching what brushes made: a road, a river bed, a hill.
// Moving it moves the change along, and switching its entity off takes it away
struct MSTRUCT(DisplayName("Terrain Modifier")) CTerrainModifierComponent final
{
    /** The ground that it works on */
    MPROPERTY(EditAnywhere, Tooltip("The ground that it works on, around the entity or along its Spline"))
    TAnyOf<FTerrainArea> Area = FTerrainCircleArea();

    /** What it does there, in order */
    MPROPERTY(EditAnywhere, Tooltip("What it does there, one after the other"))
    TArray<TAnyOf<FTerrainAction>> Actions;

    /** How far beyond the area it fades out */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How far beyond the area it fades out"))
    float Falloff = 500.0f;

    /** Modifiers with a higher number work after those with a lower one; with the same, in the order of the entities */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("Higher numbers work after lower ones, on top of them. With the same number, the "
                                    "order in the Outliner counts"))
    int32 Order = 0;

    /** True when both do the same */
    [[nodiscard]] bool operator==(const CTerrainModifierComponent& Other) const = default;
};
