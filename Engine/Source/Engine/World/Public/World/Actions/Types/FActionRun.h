#pragma once

#include "Core/Math/Types/FTransform.h"
#include "World/Types/FEntitySearch.h"

// Who does an action: a flow, an animation or your own code. Set Entity, and World when there may be no entity
struct FActionRun final : public FEntitySearch
{
public: // Functions
    /** The place Offset away from the entity that FindEntity gives for Who, as it faces: X ahead, Y to the right and Z up.
     * In a 2D scene Y is right and Z is up on the picture. The scale is 1. An error when there is no such entity */
    [[nodiscard]] TResult<FTransform> FindPlace(FStringView Who, const FVector& Offset = FVector()) const;

public: // Variables
    /** True for an entity that shows mirrored now, which mirrors the offsets of a 2D scene too */
    bool bMirror = false;
};
