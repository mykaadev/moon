#include "Sandbox/Behaviors/BReacherBehavior.h"

#include "World/Objects/MWorld.h"

void BReacherBehavior::OnUpdate(float)
{
    const FEntity Target = GetWorld().FindEntity(What);
    bReaches = false;
    if (!Target.IsValid())
    {
        return;
    }
    const FVector There = Target.ComputeWorldTransform().Location;
    const FVector Seen = GetEntity().ComputeWorldTransform().InverseTransformPosition(There);
    bReaches = Seen.X > 0.0f && FVector(Seen.X, Seen.Y, 0.0f).Length() < Distance;

    // Where it was last stays, so that the hand comes home from there
    Place = bReaches ? There : Place;
}
