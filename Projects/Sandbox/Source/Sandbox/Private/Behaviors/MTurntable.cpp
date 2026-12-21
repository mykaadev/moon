#include "Behaviors/MTurntable.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MTurntable::OnFixedUpdate(float FixedDeltaTime)
{
    if (GetEntity().HasComponent<FTransformComponent>())
    {
        const float Radians = FMath::DegreesToRadians(DegreesPerSecond * FixedDeltaTime);
        FQuat& Rotation = GetEntity().EditComponent<FTransformComponent>().Local.Rotation;
        Rotation = (FQuat::FromAxisAngle(FVector::Up(), Radians) * Rotation).GetNormalized();
    }
}
