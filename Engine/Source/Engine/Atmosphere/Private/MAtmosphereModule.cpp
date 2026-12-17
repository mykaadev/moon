#include "Atmosphere/MAtmosphere.h"
#include "Components/MComponentRegistry.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

// The sky over a 3D world: its component and the subsystem that gives it to the picture
class MAtmosphereModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        MAtmosphere::RegisterComponents(Types);
        MAtmosphere::RegisterSubsystem(Types);
    }
};

IMPLEMENT_MODULE(MAtmosphereModule)
