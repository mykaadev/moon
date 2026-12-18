#include "Atmosphere/MAtmosphere.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The sky over a 3D world: the subsystem that gives it to the frame; its components register themselves
class MAtmosphereModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MAtmosphere::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MAtmosphereModule)
