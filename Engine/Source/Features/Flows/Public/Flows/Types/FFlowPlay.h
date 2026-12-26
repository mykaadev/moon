#pragma once

#include "Assets/Types/FAssetId.h"
#include "Conditions/Types/FNamedEntity.h"
#include "Core/CoreMinimal.h"

// How a flow is started
struct FFlowPlay final
{
    /** The flow, or an asset of a type that derives from it */
    FAssetId Flow;

    /** The entity that it is about, which steps mean when they name none */
    FEntity Entity;

    /** Who plays the parts that the steps name. A name that is not here means a child of Entity, or else any entity with that name */
    TArray<FNamedEntity> Roles;

    /** What finds the run later, such as in a save; only needed for that */
    FString Name;

    /** The number of the run that waits for this one, which the step Run Flow sets; 0 for none */
    int32 Parent = 0;
};
