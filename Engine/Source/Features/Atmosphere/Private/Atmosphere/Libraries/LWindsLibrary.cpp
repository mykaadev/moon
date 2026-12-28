#include "Atmosphere/Libraries/LWindsLibrary.h"

#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "World/Objects/MWorld.h"

FVector LWindsLibrary::GetVelocity(MWorld& World, const FVector& Place)
{
    return GetVelocity(Find(World), Place);
}

TOptional<FRenderWind> LWindsLibrary::Find(MWorld& World)
{
    const SAtmosphereSubsystem* const Atmosphere = World.FindSubsystem<SAtmosphereSubsystem>();
    return Atmosphere != nullptr ? Atmosphere->FindWind(World) : TOptional<FRenderWind>();
}

FVector LWindsLibrary::GetVelocity(const TOptional<FRenderWind>& Wind, const FVector& Place)
{
    return Wind.IsSet() ? LWindFieldLibrary::GetVelocity(Wind.GetValue(), Place) : FVector::Zero();
}
