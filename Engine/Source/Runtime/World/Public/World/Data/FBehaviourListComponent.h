#pragma once

#include "CoreMinimal.h"

// The behaviours on an entity, in the order they were added. The world owns them; this list
// lets an entity find its own. Tools never show it, and it is never saved
struct FBehaviourListComponent final
{
    /** The entity's behaviours */
    TArray<class MBehaviour*> Behaviours{};
};
