#pragma once

#include "Assets/Materials/Types/MaterialsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FLinearColor.h"
#include "Core/Math/Types/FTransform.h"
#include "World/Types/FEntity.h"

// A corner of the water of a 2D scene
struct FFlatWaterCorner final
{
    /** Where it is, in the space of the entity */
    FVector Place;

    /** Where it is on the water, in centimeters: across it, then along the way it flows. The waves go by it */
    FVector2 Along;

    /** How deep the water is here, in centimeters: under its surface seen from the side, away from its shore seen from above. Below 0 is over
     * the surface, where only waves reach */
    float Depth = 0.0f;

    /** How steep it falls, from 0 for level water to 1 for a waterfall, which is all foam */
    float Falls = 0.0f;
};

// The triangles of the water of a 2D scene
struct FFlatWaterMesh final
{
    /** The corners, and three of them for each triangle */
    TArray<FFlatWaterCorner> Corners;
    TArray<int32> Indices;

    /** True for water cut through from its surface to its bottom, whose waves are its edge; false for a surface seen from above */
    bool bCut = false;
};

// Water among the sprites of a 2D scene
struct FRenderFlatWater final
{
    /** The entity that shows it */
    FEntity Entity;

    /** Its triangles, shared by every view that shows them */
    TSharedPtr<const FFlatWaterMesh> Mesh;

    /** Where the entity is */
    FTransform Place;

    /** The color that deep water has, and what the water looks like */
    FLinearColor Color;
    FWaterLook Look;

    /** Its place among the sprites, from the back to the front: over those of the same order */
    int32 DrawOrder = 0;

    /** How thick the fog of a 2D scene before it is. The renderer writes it */
    float Fog = 0.0f;
};
