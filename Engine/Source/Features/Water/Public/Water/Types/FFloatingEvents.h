#pragma once

#include "Core/CoreMinimal.h"
#include "Water/Types/WaterTypes.h"
#include "World/Types/TBehaviorEvent.h"

// What happens to an entity with a Floating component, for behaviors to bind to; never saved
struct FFloatingEvents final
{
    /** Fires after a step in which it came into water, such as to show a splash */
    TBehaviorEvent<const FWaterTouch&> OnEnterWater;

    /** Fires after a step in which it left the water */
    TBehaviorEvent<> OnLeaveWater;
};
