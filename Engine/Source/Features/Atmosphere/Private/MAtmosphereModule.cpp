#include "Atmosphere/Libraries/LWindShapesLibrary.h"
#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Atmosphere/Types/FPlantSettings.h"
#include "Atmosphere/Types/FWindSettings.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Registries/MComponentRegistry.h"

// The sky, the fog and the wind of a 3D world: the subsystem that gives them to the frame, how plants give way, and how the wind meets what is solid
class MAtmosphereModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
        SAtmosphereSubsystem::RegisterSubsystem(Types);
        Types.RegisterSceneSettings<FPlantSettings>();
        Types.RegisterSceneSettings<FWindSettings>();
        LWindShapesLibrary::RegisterCategory(Registries.GetRegistry<MDebugCategoryRegistry>());
    }
};

IMPLEMENT_MODULE(MAtmosphereModule)
