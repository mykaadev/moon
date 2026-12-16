#include "Movers/MSpinner.h"

#include "Components/Data/Components.h"
#include "Math/FQuat.h"
#include "World/MWorld.h"

void MSpinner::OnFixedUpdate(float FixedDeltaTime)
{
    const float Speed = TurnRate.Length();
    if (Speed <= 0.0f)
    {
        return;
    }
    const FQuat Turn = FQuat::FromAxisAngle(TurnRate / Speed, FMath::DegreesToRadians(Speed * FixedDeltaTime));
    FQuat& Rotation = GetEntity().EditComponent<FTransformComponent>().Local.Rotation;
    Rotation = (Rotation * Turn).GetNormalized();
}