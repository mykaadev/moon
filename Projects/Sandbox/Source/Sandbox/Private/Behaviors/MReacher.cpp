#include "Behaviors/MReacher.h"

#include "World/MWorld.h"

void MReacher::OnUpdate(float)
{
    const MEntity Target = GetWorld().FindEntity(What);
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
