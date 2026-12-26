#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Where a sprite lies among the others, from the back to the front
struct FSpriteOrder final
{
    /** The entity that it is drawn as one with; its own for a sprite that stands alone */
    FEntity Lead;

    /** The draw order of the lead */
    int32 DrawOrder = 0;

    /** How high the lead lies on the plane, when the scene orders by it */
    float Height = 0.0f;

    /** The texture of the lead */
    FAssetId Texture;

    /** Its place among those with the same lead: the lead is 0 */
    int32 Part = 0;

    /** The number of its entity, the last tie-break, the same every frame */
    uint32 Number = 0;
};
