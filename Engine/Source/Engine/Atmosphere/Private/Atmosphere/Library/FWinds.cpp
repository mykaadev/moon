#include "Atmosphere/Library/FWinds.h"

#include "Atmosphere/MAtmosphere.h"
#include "Rendering/Library/FWindField.h"
#include "World/MWorld.h"

FVector FWinds::GetVelocity(MWorld& World, const FVector& Place)
{
    const MAtmosphere* const Atmosphere = World.FindSubsystem<MAtmosphere>();
    const TOptional<FRenderWind> Wind = Atmosphere != nullptr ? Atmosphere->FindWind(World) : TOptional<FRenderWind>();
    return Wind.IsSet() ? FWindField::GetVelocity(Wind.GetValue(), Place) : FVector::Zero();
}
