#include "Atmosphere/Libraries/LWindsLibrary.h"

#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Rendering/Libraries/LWindFieldLibrary.h"
#include "World/Objects/MWorld.h"

FVector LWindsLibrary::GetVelocity(MWorld& World, const FVector& Place)
{
    const SAtmosphereSubsystem* const Atmosphere = World.FindSubsystem<SAtmosphereSubsystem>();
    const TOptional<FRenderWind> Wind = Atmosphere != nullptr ? Atmosphere->FindWind(World) : TOptional<FRenderWind>();
    return Wind.IsSet() ? LWindFieldLibrary::GetVelocity(Wind.GetValue(), Place) : FVector::Zero();
}
