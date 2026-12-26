#include "Sandbox/Behaviors/BTurntableBehavior.h"

#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BTurntableBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    if (GetEntity().HasComponent<CTransformComponent>())
    {
        const float Radians = LMathLibrary::DegreesToRadians(DegreesPerSecond * FixedDeltaTime);
        FQuat& Rotation = GetEntity().EditComponent<CTransformComponent>().Local.Rotation;
        Rotation = (FQuat::FromAxisAngle(FVector::Up(), Radians) * Rotation).GetNormalized();
    }
}
