#include "Gameplay/Movers/Behaviors/BSpinnerBehavior.h"

#include "Core/Math/Types/FQuat.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BSpinnerBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    const float Speed = TurnRate.Length();
    if (Speed <= 0.0f)
    {
        return;
    }
    const FQuat Turn = FQuat::FromAxisAngle(TurnRate / Speed, LMathLibrary::DegreesToRadians(Speed * FixedDeltaTime));
    FQuat& Rotation = GetEntity().EditComponent<CTransformComponent>().Local.Rotation;
    Rotation = (Rotation * Turn).GetNormalized();
}