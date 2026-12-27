#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Atmosphere/Types/FPlantSettings.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/Registries/MComponentRegistry.h"

// The sky, the fog and the wind of a 3D world: the subsystem that gives them to the frame, and how plants give way
class MAtmosphereModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        SAtmosphereSubsystem::RegisterSubsystem(Types);
        Types.RegisterSceneSettings<FPlantSettings>();
    }
};

IMPLEMENT_MODULE(MAtmosphereModule)
