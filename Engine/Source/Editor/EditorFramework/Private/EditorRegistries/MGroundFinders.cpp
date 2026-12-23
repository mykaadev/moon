#include "EditorRegistries/MGroundFinders.h"

TOptional<FVector> MGroundFinders::FindPlace(MEntity Entity, const FToolViewInput& Input) const
{
    const TOptional<FToolViewHit> Hit = Input.FindHit ? Input.FindHit() : TOptional<FToolViewHit>();
    if (!Hit.IsSet())
    {
        return {};
    }
    for (const FGroundFinderDesc& Desc : GetAll())
    {
        if (const TOptional<FVector> Place = Desc.Find(Entity, *Hit, Input); Place.IsSet())
        {
            return Place;
        }
    }
    return Hit->Location;
}
