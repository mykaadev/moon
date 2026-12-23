#pragma once

#include "CoreMinimal.h"
#include "Reflection/TAnyOf.h"
#include "Terrain/Volumes/TerrainShapes.h"

// What a volume does to the ground
enum class ETerrainVolumeUse : uint8
{
    Dig, // Takes the ground away: a cave, a tunnel
    Add, // Adds ground: an arch, a rock that hangs over
};

// Digs a cave or a tunnel into the terrain it is a child of, or adds ground such as an arch, without touching what brushes
// made. Moving it moves the cave along, and switching its entity off takes it away
struct MSTRUCT(DisplayName("Terrain Volume")) FTerrainVolumeComponent final
{
    /** Its shape */
    MPROPERTY(EditAnywhere, Tooltip("Its shape, around the entity or along its Spline"))
    TAnyOf<FTerrainShape> Shape = FTerrainCaveShape();

    /** Whether it takes ground away or adds it */
    MPROPERTY(EditAnywhere, Tooltip("Dig takes the ground away, Add adds ground"))
    ETerrainVolumeUse Use = ETerrainVolumeUse::Dig;

    /** How round the edge is where it meets the ground and the volumes before it */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How round the edge is where it meets the ground and other volumes"))
    float Blend = 60.0f;

    /** How far its walls go in and out, so they look like rock */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How far its walls go in and out, so they look like rock. 0: smooth"))
    float Roughness = 60.0f;

    /** How large those bumps are */
    MPROPERTY(EditAnywhere, ClampMin(10.0f), Units("cm"), Tooltip("How large the bumps of its walls are"))
    float Bumps = 600.0f;

    /** The number of the surface that its walls show, counted from 1; 0 for what the ground above shows */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(16), Tooltip("The number of the surface that its walls show, in the terrain's Layers from 1. 0: the same as the ground above them"))
    int32 Surface = 0;

    /** How far around its openings the ground shows that surface too */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"), Tooltip("How far around its openings the ground shows that surface too"))
    float Seam = 250.0f;

    /** Volumes with a higher number work after those with a lower one; with the same, in the order of the entities */
    MPROPERTY(EditAnywhere, Tooltip("Higher numbers work after lower ones: a pillar added after a cave stands in it. With the same number, the order in the Outliner counts"))
    int32 Order = 0;

    /** True when both do the same */
    [[nodiscard]] bool operator==(const FTerrainVolumeComponent& Other) const = default;
};
