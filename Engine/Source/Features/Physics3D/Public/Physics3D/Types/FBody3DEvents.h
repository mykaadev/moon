#pragma once

#include "Core/CoreMinimal.h"
#include "Physics3D/Types/Physics3DTypes.h"
#include "World/Types/TBehaviorEvent.h"

// What happens to an entity's 3D body, for behaviors to bind to; never saved
struct FBody3DEvents final
{
    /** Fires after the physics step in which the body began to touch another or a sensor */
    TBehaviorEvent<const FTouch3D&> OnTouchBegin;

    /** Fires after the physics step in which the body stopped touching Other, or left it */
    TBehaviorEvent<FEntity> OnTouchEnd;
};
