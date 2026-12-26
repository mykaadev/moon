#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/Registries/MComponentRegistry.h"

// The sky over a 3D world: the subsystem that gives it to the frame; its components register themselves
class MAtmosphereModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        SAtmosphereSubsystem::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MAtmosphereModule)
