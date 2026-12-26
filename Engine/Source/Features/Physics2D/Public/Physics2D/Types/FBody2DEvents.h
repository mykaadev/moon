#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Types/Physics2DTypes.h"
#include "World/Types/TBehaviorEvent.h"

// What happens to an entity's body, for behaviors to bind to. Never saved
struct FBody2DEvents final
{
    /** Fires after the physics step in which the body began to touch another or a sensor */
    TBehaviorEvent<const FTouch2D&> OnTouchBegin;

    /** Fires after the physics step in which the body stopped touching Other, or left it */
    TBehaviorEvent<FEntity> OnTouchEnd;
};
